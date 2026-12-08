-- Linux-only build speed optimizations (fast linker, -O2 Release, -g1 Debug).
-- Has no effect on other platforms. Include after the "OpenAssetTools" workspace is defined.

newoption {
    trigger = "linker",
    value = "LINKER",
    description = "Linker to use on Linux (default: auto, prefers mold then lld)",
    allowed = {
        { "auto", "Use mold if available, then lld, otherwise the compiler default" },
        { "mold", "Use mold" },
        { "lld", "Use lld" },
        { "gold", "Use gold" },
        { "ld", "Use the default GNU ld" }
    },
    default = "auto"
}
newoption {
    trigger = "full-optimize",
    description = "Use -O3 instead of -O2 for Release builds on Linux"
}
newoption {
    trigger = "full-debug",
    description = "Use full -g debug info instead of -g1 for Debug builds on Linux"
}

local function commandExists(name)
    -- Only ever shell out on Linux hosts
    if os.host() ~= "linux" then
        return false
    end
    local handle = io.popen("command -v " .. name .. " 2>/dev/null")
    if not handle then
        return false
    end
    local result = handle:read("*a")
    handle:close()
    return result ~= nil and result:match("%S") ~= nil
end

local function chooseLinker()
    local requested = _OPTIONS["linker"] or "auto"
    if requested == "auto" then
        if commandExists("mold") then return "mold" end
        if commandExists("lld") or commandExists("ld.lld") then return "lld" end
        return nil
    elseif requested == "ld" then
        return nil
    end
    return requested
end

workspace "OpenAssetTools"
    filter "system:linux"
        local linker = chooseLinker()
        if linker then
            print("Using linker: " .. linker)
            linkoptions { "-fuse-ld=" .. linker }
        end
    filter {}

    if not _OPTIONS["full-optimize"] then
        filter { "system:linux", "configurations:Release" }
            optimize "On"
        filter {}
    end

    if not _OPTIONS["full-debug"] then
        filter { "system:linux", "configurations:Debug" }
            buildoptions { "-g1" }
        filter {}
    end
    filter {}
