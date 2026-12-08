-- Opt-in standard library precompiled header (--pch) for the largest pure C++ projects.
--
-- The header is force-included, so no source file needs to include it:
--   * vs20xx: pchheader + forceincludes with the same bare name. MSVC accepts /Yu together with /FI
--     when both name the header identically; oat_stdlib_pch.cpp is compiled with /Yc.
--   * gmake: Premake already passes "-include <objdir>/oat_stdlib_pch.h" (an empty placeholder next
--     to the .gch) to every C++ file of a project with a pchheader, so forceincludes is not set there,
--     which would include the header a second time. If GCC/Clang reject the .gch the placeholder is
--     empty and the sources still compile from their own includes.
--
-- It is off by default because precompiled headers are not cacheable by sccache (MSVC /Yc /Yu) and
-- need special sloppiness settings in ccache, and CI plus scripts/build.sh rely on those caches.
--
-- Include this after the project scripts (src/*.lua) and before their project() functions run.

newoption {
    trigger = "pch",
    description = "Use a precompiled standard library header for the largest pure C++ projects"
}

Pch = {}

Pch.Folder = path.join(_MAIN_SCRIPT_DIR, "tools/scripts/pch")
Pch.Header = "oat_stdlib_pch.h"
Pch.Source = path.join(Pch.Folder, "oat_stdlib_pch.cpp")
Pch.Projects = {
    "Common",
    "Parser",
    "ZoneCodeGeneratorLib",
    "ZoneCommon",
    "ZoneLoading",
    "ZoneWriting",
    "ObjCommon",
    "ObjCompiling",
    "ObjLoading",
    "ObjWriting"
}

-- Adds the precompiled header to the project that is currently being defined
function Pch:apply()
    filter {}
    includedirs { self.Folder }
    files { self.Source }
    vpaths { ["PCH"] = { self.Source } }
    pchheader(self.Header)
    pchsource(self.Source)

    filter "action:vs*"
        forceincludes { self.Header }
    filter {}
end

if _OPTIONS["pch"] then
    for _, name in ipairs(Pch.Projects) do
        local module = _G[name]
        if module == nil or module.project == nil then
            error("pch.lua: " .. name .. ":project() does not exist; include this file after src/" .. name .. ".lua")
        end

        local original = module.project
        module.project = function(self, ...)
            original(self, ...)
            Pch:apply()
        end
    end
end
