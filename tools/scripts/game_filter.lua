-- Reduced builds: --treyarch-only, --no-tests and --fast (both).
-- The options themselves are declared in tools/scripts/options.lua.
-- Include this after the src/*.lua project scripts (so ZoneCode exists)
-- and before any project is declared that depends on the game list.

local disabledGames = { "IW3", "IW4", "IW5", "QOS" }

function IsTreyarchOnly()
    return _OPTIONS["treyarch-only"] ~= nil or _OPTIONS["fast"] ~= nil
end

function IsNoTests()
    return _OPTIONS["no-tests"] ~= nil or _OPTIONS["fast"] ~= nil
end

function IsGameEnabled(gameName)
    if not IsTreyarchOnly() then
        return true
    end

    local upperGameName = string.upper(gameName)
    for _, disabledGame in ipairs(disabledGames) do
        if upperGameName == disabledGame then
            return false
        end
    end

    return true
end

if IsTreyarchOnly() then
    for _, game in ipairs(disabledGames) do
        ZoneCode.Assets[game] = nil
    end

    local root = _MAIN_SCRIPT_DIR
    local removedPatterns = {
        path.join(root, "**/Game/IW3/**"),
        path.join(root, "**/Game/IW4/**"),
        path.join(root, "**/Game/IW5/**"),
        path.join(root, "**/Game/QOS/**"),
        path.join(root, "**/ProcessorIW4xDecryption.*"),
        path.join(root, "raw/iw3/**"),
        path.join(root, "raw/iw4/**"),
        path.join(root, "raw/iw5/**"),
    }

    -- A workspace-level removefiles only affects files added before it, so it cannot
    -- remove files that projects add later. Instead append the removal to every project
    -- right before baking, after all project scripts have run.
    premake.override(premake.main, "preBake", function(base)
        for wks in premake.global.eachWorkspace() do
            workspace(wks.name)
            filter {}
            defines { "OAT_TREYARCH_ONLY" }

            for prj in premake.container.eachChild(wks, premake.project) do
                project(prj.name)
                filter {}
                removefiles(removedPatterns)
            end
        end

        base()
    end)
end
