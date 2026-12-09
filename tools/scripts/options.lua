newoption {
    trigger = "oat-version",
    description = "Set the OAT version being compiled.",
    value = "VERSION",
    default = "_" -- An empty string is not recognized as a default
}
newoption {
    trigger = "debug-structureddatadef",
    description = "Activate additional debugging logic for StructuredDataDef assets"
}
newoption {
    trigger = "debug-techset",
    description = "Activate additional debugging logic for Techset assets"
}
newoption {
    trigger = "experimental-material-compilation",
    description = "Activate experimental material compilation support"
}

-- ModMan is currently experimental and deactivated by default.
-- For more information see src/ModMan/README.md
newoption {
    trigger = "modman",
    description = "Activate experimental compilation of ModMan (OAT GUI)"
}

-- Reduced builds for faster iteration. See tools/scripts/game_filter.lua.
newoption {
    trigger = "all-games",
    description = "Build all games including IW3, IW4, IW5 and QOS (default is Treyarch T4, T5, T6 only)"
}
newoption {
    trigger = "treyarch-only",
    description = "Build only Treyarch CoD games (T4, T5, T6) — enabled by default; kept for compatibility"
}
newoption {
    trigger = "no-tests",
    description = "Skip Catch2 and all test projects"
}
newoption {
    trigger = "fast",
    description = "Shorthand for --no-tests (Treyarch-only and unity batching are already enabled by default)"
}
