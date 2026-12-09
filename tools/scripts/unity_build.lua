-- Unity (jumbo) batching for the hand-written sources of the large C++ component projects.
--
-- tools/scripts/zonecode_unity.lua already batches the generated ZoneCode sources. This module does
-- the same for the hand-written .cpp files of the component libraries: each project receives a few
-- unity .cpp files under build/src/Unity/<Project>/ that #include a chunk of its sources, so the
-- heavy headers are parsed once per chunk instead of once per source file.
--
-- It is enabled by --fast or --unity and disabled by --no-unity (which also disables the ZoneCode
-- batching), so plain "generate" output and upstream CI are unchanged.
--
-- Rules that keep the batches safe without touching any upstream source:
--   * Chunks never mix games. Files below a "Game/<Name>/" directory usually do
--     "using namespace <Name>;" and reuse class names across games, so every game gets its own
--     chunks, and game-independent files get theirs.
--   * Chunks are formed from the sorted file list, so related files of one directory end up together
--     and the output is deterministic.
--   * Files that collide with other files when concatenated (identical names in anonymous namespaces,
--     file-scope "using namespace" that makes later lookups ambiguous, macros, ...) are listed in
--     UnityBuild.Exclude and stay standalone translation units.
--   * Sources generated at build time (source templating) are never batched; they live in the
--     project's build folder and are left alone.
--
-- The unity files are written with os.writefile_ifnotequal, so regenerating the project files never
-- changes their timestamps unless their content changes. Compilers record the #included .cpp files
-- as dependencies, so editing a batched source still rebuilds its unity file.
--
-- The batching is applied in premake.main.preBake, after every project script has run. Disabled games
-- (tools/scripts/game_filter.lua) are left out with the same rules game_filter.lua uses.
--
-- Additionally, on Linux Release builds the build-time-only tools (ZoneCodeGeneratorLib,
-- ZoneCodeGenerator, RawTemplater) are compiled with -O1: they only run for a few seconds during the
-- build, and compiling them with -O2 costs far more than it saves. Runtime tools are unaffected.
--
-- Include this after tools/scripts/pch.lua.

newoption {
    trigger = "unity",
    description = "Compile the large component projects in unity batches (implied by --fast; --no-unity disables it)"
}

newoption {
    trigger = "unity-size",
    value = "COUNT",
    description = "Number of hand-written .cpp files per unity file (default: 12)"
}

UnityBuild = {}

UnityBuild.ChunkSize = tonumber(_OPTIONS["unity-size"]) or 12
if UnityBuild.ChunkSize < 1 then
    UnityBuild.ChunkSize = 12
end

UnityBuild.SourceFolder = path.join(_MAIN_SCRIPT_DIR, "src")
UnityBuild.UnityFolder = path.join(_MAIN_SCRIPT_DIR, "build/src/Unity")

UnityBuild.Projects = {
    "ZoneCodeGeneratorLib",
    "Parser",
    "Common",
    "ZoneCommon",
    "ZoneLoading",
    "ZoneWriting",
    "ObjCommon",
    "ObjCompiling",
    "ObjLoading",
    "ObjWriting"
}

-- Sources that stay standalone translation units, relative to src/<Project>/.
-- Every entry collides with another source of the same project when concatenated.
UnityBuild.Exclude = {
}

-- Headers that leave macros defined for everything that follows them (zlib's internal headers
-- define "local", "Assert", "Trace", ...). A source including one is only ever the last file of a
-- unity file.
UnityBuild.MacroLeakingHeaders = {
    ["zutil.h"] = true,
    ["gzguts.h"] = true
}

-- Build-time-only tools and test projects compiled with -O1 on Linux Release builds
UnityBuild.BuildTimeTools = {
    "ZoneCodeGeneratorLib",
    "ZoneCodeGenerator",
    "RawTemplater",
    "catch2",
    "Catch2Common",
    "ObjCommonTestUtils",
    "ParserTestUtils",
    "CommonTests",
    "ObjCommonTests",
    "ObjCompilingTests",
    "ObjLoadingTests",
    "ObjWritingTests",
    "ParserTests",
    "SystemTests",
    "UnlinkingTests",
    "ZoneCodeGeneratorLibTests",
    "ZoneCommonTests"
}

function UnityBuild:isEnabled()
    return _OPTIONS["no-unity"] == nil
end

-- Mirrors the removal rules of tools/scripts/game_filter.lua
local function isSourceEnabled(relativePath)
    local game = relativePath:match("^Game/([^/]+)/") or relativePath:match("/Game/([^/]+)/")
    if game ~= nil and IsGameEnabled ~= nil and not IsGameEnabled(game) then
        return false
    end
    if IsTreyarchOnly ~= nil and IsTreyarchOnly() and relativePath:find("ProcessorIW4xDecryption", 1, true) then
        return false
    end
    return true
end

local function groupOf(relativePath)
    return relativePath:match("^Game/([^/]+)/") or relativePath:match("/Game/([^/]+)/") or "Common"
end

-- ---------------------------------------------------------------------------------------------
-- Source analysis
--
-- Many sources define helpers with the same names (CAPTURE_NAME, TAG_*, Create, ...) in anonymous
-- namespaces or as file-scope statics. Concatenated into one translation unit those collide, or
-- worse, silently change overload resolution. Instead of excluding such files, every source is
-- scanned for the names it gives internal linkage, the macros it leaks and the using-directives it
-- places at namespace scope, and two sources only share a unity file when none of these can affect
-- the other one. The scan is a conservative token-level approximation: it may see more names than
-- a compiler would, which only splits batches further.
-- ---------------------------------------------------------------------------------------------

local MULTI_CHAR_OPERATORS = { "::", "==", "!=", "<=", ">=", "->", "&&", "||", "<<", ">>", "+=", "-=", "*=", "/=", "|=", "&=", "^=", "%=", "++", "--" }

-- Removes comments and the contents of string and character literals.
-- Returns the stripped code and the list of preprocessor lines.
local function stripSource(text)
    local out = {}
    local directives = {}
    local pos = 1
    local len = #text
    local atLineStart = true

    while pos <= len do
        local s = text:find("[/\"'#\n]", pos)
        if s == nil then
            table.insert(out, text:sub(pos))
            break
        end

        local before = text:sub(pos, s - 1)
        table.insert(out, before)
        if before:find("[^%s]") then
            atLineStart = false
        end

        local c = text:sub(s, s)
        if c == "\n" then
            table.insert(out, "\n")
            atLineStart = true
            pos = s + 1
        elseif c == "#" and atLineStart then
            -- Preprocessor line including continuations
            local e = s
            while true do
                local nl = text:find("\n", e)
                if nl == nil then
                    e = len + 1
                    break
                end
                local lineEnd = nl - 1
                if text:sub(lineEnd, lineEnd) == "\r" then
                    lineEnd = lineEnd - 1
                end
                if text:sub(lineEnd, lineEnd) == "\\" then
                    e = nl + 1
                else
                    e = nl
                    break
                end
            end
            local directive = text:sub(s, e - 1)
            -- Comments inside a directive
            directive = directive:gsub("/%*.-%*/", " "):gsub("//[^\n]*", "")
            table.insert(directives, directive)
            pos = e
        elseif c == "/" and text:sub(s + 1, s + 1) == "/" then
            local nl = text:find("\n", s)
            pos = nl or (len + 1)
        elseif c == "/" and text:sub(s + 1, s + 1) == "*" then
            local e = text:find("*/", s + 2, true)
            local comment = text:sub(s, (e or len) + 1)
            local _, newlines = comment:gsub("\n", "")
            table.insert(out, " " .. string.rep("\n", newlines))
            pos = e and (e + 2) or (len + 1)
        elseif c == "/" then
            table.insert(out, "/")
            pos = s + 1
        elseif c == "#" then
            table.insert(out, "#")
            pos = s + 1
        else
            atLineStart = false
            local prefix = before:match("([%w_]*)$")
            if c == '"' and prefix ~= nil and prefix:match("R$") and prefix:match("^[uUL8]*R$") then
                -- Raw string literal R"delim( ... )delim"
                local open = text:find("(", s + 1, true)
                local delimiter = text:sub(s + 1, open - 1)
                local _, e = text:find(")" .. delimiter .. '"', open + 1, true)
                table.insert(out, '""')
                pos = (e or len) + 1
            elseif c == "'" and prefix ~= nil and prefix:match("^%d") then
                -- Digit separator
                table.insert(out, "'")
                pos = s + 1
            else
                local i = s + 1
                while i <= len do
                    local ch = text:sub(i, i)
                    if ch == "\\" then
                        i = i + 2
                    elseif ch == c or ch == "\n" then
                        break
                    else
                        i = i + 1
                    end
                end
                table.insert(out, c .. c)
                pos = i + 1
            end
        end
    end

    return table.concat(out), directives
end

local function tokenize(code)
    local tokens = {}
    local pos = 1
    local len = #code

    while true do
        local s = code:find("[^%s]", pos)
        if s == nil then
            break
        end

        local _, e = code:find("^[%a_][%w_]*", s)
        if e ~= nil then
            table.insert(tokens, code:sub(s, e))
            pos = e + 1
        else
            _, e = code:find("^%.?%d[%w_%.']*", s)
            if e ~= nil then
                table.insert(tokens, "0")
                pos = e + 1
            else
                local two = code:sub(s, s + 1)
                local matched = false
                for _, op in ipairs(MULTI_CHAR_OPERATORS) do
                    if two == op then
                        table.insert(tokens, op)
                        pos = s + 2
                        matched = true
                        break
                    end
                end
                if not matched then
                    table.insert(tokens, code:sub(s, s))
                    pos = s + 1
                end
            end
        end
    end

    return tokens
end

local function isIdentifier(token)
    return token:match("^[%a_][%w_]*$") ~= nil
end

local DECLARATION_NOISE = {
    ["const"] = true, ["constexpr"] = true, ["constinit"] = true, ["consteval"] = true, ["static"] = true,
    ["inline"] = true, ["final"] = true, ["override"] = true, ["noexcept"] = true, ["volatile"] = true,
    ["mutable"] = true, ["extern"] = true, ["thread_local"] = true, ["virtual"] = true, ["explicit"] = true
}

-- Name declared by a namespace-scope statement (tokens up to, not including, its terminating ; or {)
local function declaredNames(statement, opensBlock)
    local names = {}

    -- Skip template headers
    local first = 1
    while statement[first] == "template" do
        local depth = 0
        local i = first + 1
        while i <= #statement do
            local t = statement[i]
            if t == "<" then
                depth = depth + 1
            elseif t == ">" then
                depth = depth - 1
            elseif t == ">>" then
                depth = depth - 2
            end
            i = i + 1
            if depth <= 0 then
                break
            end
        end
        first = i
    end

    if first > #statement then
        return names
    end

    -- using X = ...;
    if statement[first] == "using" then
        if isIdentifier(statement[first + 1] or "") and statement[first + 2] == "=" then
            table.insert(names, statement[first + 1])
        end
        return names
    end

    -- class/struct/union/enum declarations
    for i = first, #statement do
        local t = statement[i]
        if t == "=" or t == "(" then
            break
        end
        if t == "class" or t == "struct" or t == "union" or t == "enum" or t == "concept" then
            local j = i + 1
            while statement[j] == "class" or statement[j] == "struct" or statement[j] == "[" or statement[j] == "]" do
                j = j + 1
            end
            if isIdentifier(statement[j] or "") then
                table.insert(names, statement[j])
            end
            return names
        end
    end

    -- Functions and variables: the identifier before the first top-level "=" or "(", or the last one
    local angle = 0
    local candidate = nil
    for i = first, #statement do
        local t = statement[i]
        if t == "<" then
            angle = angle + 1
        elseif t == ">" then
            angle = math.max(angle - 1, 0)
        elseif t == ">>" then
            angle = math.max(angle - 2, 0)
        elseif angle == 0 and (t == "=" or t == "(" or t == "{" or t == "[") then
            break
        elseif isIdentifier(t) and not DECLARATION_NOISE[t] and statement[i - 1] ~= "::" and statement[i + 1] ~= "::" then
            candidate = t
        end
    end

    if candidate ~= nil and candidate ~= "operator" then
        table.insert(names, candidate)
    end
    return names
end

-- Scans one source file. Returns
--   internal:   names with internal linkage (anonymous namespaces, file-scope statics)
--   macros:     macros still defined at the end of the file
--   directives: namespaces named in namespace-scope using-directives
--   identifiers: every identifier used in the file
local function analyzeSource(file)
    local text = io.readfile(file)
    if text == nil then
        error("unity_build.lua: cannot read " .. file)
    end

    local code, directives = stripSource(text)
    local tokens = tokenize(code)

    local info = { internal = {}, macros = {}, directives = {}, identifiers = {} }

    for _, directive in ipairs(directives) do
        local name = directive:match("^#%s*define%s+([%a_][%w_]*)")
        if name ~= nil then
            info.macros[name] = true
        end
        name = directive:match("^#%s*undef%s+([%a_][%w_]*)")
        if name ~= nil then
            info.macros[name] = nil
        end
        local header = directive:match("^#%s*include%s*[<\"]([^>\"]+)[>\"]")
        if header ~= nil and UnityBuild.MacroLeakingHeaders[path.getname(header)] then
            info.includesLeakingHeader = true
        end
        -- Identifiers used inside macros (e.g. macro bodies) count as used
        for identifier in directive:gmatch("[%a_][%w_]*") do
            info.identifiers[identifier] = true
        end
    end

    for _, token in ipairs(tokens) do
        if isIdentifier(token) then
            info.identifiers[token] = true
        end
    end

    -- Scope stack: "ns" (named namespace / extern block), "anon" (anonymous namespace), "other"
    local scopes = {}
    local anonDepth = 0
    local otherDepth = 0
    local statement = {}
    local parenDepth = 0

    local function addNames(names)
        for _, name in ipairs(names) do
            info.internal[name] = true
        end
    end

    local function isInternal(stmt)
        if anonDepth > 0 then
            return true
        end
        for _, t in ipairs(stmt) do
            if t == "static" then
                return true
            end
            if t == "(" or t == "=" then
                break
            end
        end
        return false
    end

    local i = 1
    while i <= #tokens do
        local t = tokens[i]

        if otherDepth > 0 then
            -- Inside a class, function or initializer body
            if t == "{" then
                otherDepth = otherDepth + 1
            elseif t == "}" then
                otherDepth = otherDepth - 1
            end
        elseif t == "(" then
            parenDepth = parenDepth + 1
            table.insert(statement, t)
        elseif t == ")" then
            parenDepth = math.max(parenDepth - 1, 0)
            table.insert(statement, t)
        elseif parenDepth > 0 then
            -- Braces inside parentheses belong to an expression
            table.insert(statement, t)
        elseif t == ";" then
            if statement[1] == "using" and statement[2] == "namespace" then
                local name = {}
                for k = 3, #statement do
                    table.insert(name, statement[k])
                end
                info.directives[table.concat(name)] = true
            elseif statement[1] == "namespace" and isInternal(statement) then
                -- namespace alias
                if isIdentifier(statement[2] or "") and statement[3] == "=" then
                    info.internal[statement[2]] = true
                end
            elseif #statement > 0 and isInternal(statement) then
                addNames(declaredNames(statement, false))
            end
            statement = {}
        elseif t == "{" then
            local first = statement[1]
            if first == "inline" and statement[2] == "namespace" then
                table.remove(statement, 1)
                first = "namespace"
            end
            if first == "namespace" then
                if #statement == 1 then
                    table.insert(scopes, "anon")
                    anonDepth = anonDepth + 1
                else
                    table.insert(scopes, "ns")
                end
            elseif first == "extern" and #statement == 2 then
                -- extern "C" {
                table.insert(scopes, "ns")
            else
                if #statement > 0 and isInternal(statement) then
                    addNames(declaredNames(statement, true))
                    -- Unscoped enumerators are internal names as well
                    if statement[1] == "enum" and statement[2] ~= "class" and statement[2] ~= "struct" then
                        local k = i + 1
                        local depth = 1
                        while k <= #tokens and depth > 0 do
                            if tokens[k] == "{" then
                                depth = depth + 1
                            elseif tokens[k] == "}" then
                                depth = depth - 1
                            elseif depth == 1 and isIdentifier(tokens[k]) and (tokens[k - 1] == "{" or tokens[k - 1] == ",") then
                                info.internal[tokens[k]] = true
                            end
                            k = k + 1
                        end
                    end
                end
                otherDepth = 1
            end
            statement = {}
        elseif t == "}" then
            local scope = table.remove(scopes)
            if scope == "anon" then
                anonDepth = anonDepth - 1
            end
            statement = {}
        else
            table.insert(statement, t)
        end

        i = i + 1
    end

    -- Macros left defined by the file or by headers it includes can affect any code that follows,
    -- including headers first included by a later file, which this scan cannot see
    info.leaksMacros = info.includesLeakingHeader or next(info.macros) ~= nil

    return info
end

local function intersects(names, identifiers)
    for name, _ in pairs(names) do
        if identifiers[name] then
            return true
        end
    end
    return false
end

local function directivesDiffer(a, b)
    for name, _ in pairs(a.directives) do
        if not b.directives[name] then
            return true
        end
    end
    for name, _ in pairs(b.directives) do
        if not a.directives[name] then
            return true
        end
    end
    return false
end

-- Whether two sources may share a translation unit
local function compatible(a, b)
    -- Internal names of one file must not appear in the other one at all
    if intersects(a.internal, b.identifiers) or intersects(b.internal, a.identifiers) then
        return false
    end
    -- Leaked macros must not touch the other file
    if intersects(a.macros, b.identifiers) or intersects(b.macros, a.identifiers) then
        return false
    end
    -- Namespace-scope using-directives change name lookup in every following file
    if directivesDiffer(a, b) then
        return false
    end
    return true
end

-- Packs sources into chunks of compatible files (first fit, in sorted order).
-- A chunk holds at most one file that leaks macros, and that file is always included last.
function UnityBuild:pack(sources)
    local chunks = {}
    for _, source in ipairs(sources) do
        local info = analyzeSource(source)
        local target = nil
        for _, chunk in ipairs(chunks) do
            if #chunk.infos < self.ChunkSize and not (info.leaksMacros and chunk.leaker ~= nil) then
                local ok = true
                for _, other in ipairs(chunk.infos) do
                    if not compatible(info, other) then
                        ok = false
                        break
                    end
                end
                if ok then
                    target = chunk
                    break
                end
            end
        end
        if target == nil then
            target = { files = {}, infos = {} }
            table.insert(chunks, target)
        end
        if info.leaksMacros then
            target.leaker = source
        else
            table.insert(target.files, source)
        end
        table.insert(target.infos, info)
    end

    for _, chunk in ipairs(chunks) do
        if chunk.leaker ~= nil then
            table.insert(chunk.files, chunk.leaker)
        end
    end
    return chunks
end

local function writeUnityFile(absolutePath, includes)
    local lines = {
        "// ====================================================================",
        "// This file has been generated by tools/scripts/unity_build.lua.",
        "// Do not modify. Regenerate the project files instead.",
        "// ====================================================================",
        ""
    }

    for _, include in ipairs(includes) do
        table.insert(lines, '#include "' .. include .. '"')
    end
    table.insert(lines, "")

    os.mkdir(path.getdirectory(absolutePath))
    local ok, err = os.writefile_ifnotequal(table.concat(lines, "\n"), absolutePath)
    if ok == nil or ok < 0 then
        error("Could not write unity file " .. absolutePath .. ": " .. tostring(err))
    end
end

-- Returns the absolute paths of the batched sources and of the unity files replacing them
function UnityBuild:createBatches(projectName)
    local projectFolder = path.join(self.SourceFolder, projectName)
    local unityFolder = path.join(self.UnityFolder, projectName)

    local excluded = {}
    for _, file in ipairs(self.Exclude[projectName] or {}) do
        excluded[file] = true
    end

    local sources = os.matchfiles(path.join(projectFolder, "**.cpp"))
    table.sort(sources)

    local groups = {}
    local groupNames = {}
    for _, source in ipairs(sources) do
        local relativePath = path.getrelative(projectFolder, source)
        if isSourceEnabled(relativePath) and not excluded[relativePath] then
            local group = groupOf(relativePath)
            if groups[group] == nil then
                groups[group] = {}
                table.insert(groupNames, group)
            end
            table.insert(groups[group], source)
        end
    end
    table.sort(groupNames)

    local batched = {}
    local unityFiles = {}
    for _, group in ipairs(groupNames) do
        local chunkIndex = 0
        for _, chunk in ipairs(self:pack(groups[group])) do
            -- A chunk of a single file gains nothing from batching
            if #chunk.files > 1 then
                local includes = {}
                for _, source in ipairs(chunk.files) do
                    table.insert(includes, path.getrelative(unityFolder, source))
                    table.insert(batched, source)
                end

                chunkIndex = chunkIndex + 1
                local unityFile = path.join(unityFolder, "unity_" .. projectName .. "_" .. string.lower(group) .. "_" .. chunkIndex .. ".cpp")
                writeUnityFile(unityFile, includes)
                table.insert(unityFiles, unityFile)
            end
        end
    end

    -- Remove unity files of earlier generations that are no longer part of the project
    local current = {}
    for _, unityFile in ipairs(unityFiles) do
        current[path.getabsolute(unityFile)] = true
    end
    for _, existing in ipairs(os.matchfiles(path.join(unityFolder, "*.cpp"))) do
        if not current[path.getabsolute(existing)] then
            os.remove(existing)
        end
    end

    return batched, unityFiles
end

if UnityBuild:isEnabled() then
    premake.override(premake.main, "preBake", function(base)
        for wks in premake.global.eachWorkspace() do
            workspace(wks.name)
            for prj in premake.container.eachChild(wks, premake.project) do
                for _, name in ipairs(UnityBuild.Projects) do
                    if prj.name == name then
                        local batched, unityFiles = UnityBuild:createBatches(name)
                        project(name)
                        filter {}
                        removefiles(batched)
                        files(unityFiles)
                        vpaths { ["Unity"] = path.join(UnityBuild.UnityFolder, name, "*.cpp") }
                        print("Unity build: " .. name .. ": " .. #batched .. " sources in " .. #unityFiles .. " unity files")
                    end
                end
            end
        end

        base()
    end)
end

-- Build-time-only tools: optimize for compile time on Linux Release builds.
-- -O1 is appended after the -O2 of "optimize", so it takes precedence on GCC and Clang.
premake.override(premake.main, "preBake", function(base)
    for wks in premake.global.eachWorkspace() do
        workspace(wks.name)
        for prj in premake.container.eachChild(wks, premake.project) do
            for _, name in ipairs(UnityBuild.BuildTimeTools) do
                if prj.name == name then
                    project(name)
                    filter { "system:linux", "configurations:Release" }
                        buildoptions { "-O1" }
                    filter {}
                end
            end
        end
    end

    base()
end)
