-- AdversityFramework SKSE plugin
-- Build:   xmake            (first run: xmake f -m releasedbg)
-- Deploy:  with XSE_TES5_GAME_PATH (or XSE_TES5_MODS_PATH) set, `xmake install` copies the DLL and PDB
--          into the game's Data folder (or the mod folder).

set_xmakever("3.0.0")

includes("lib/commonlibsse-ng")

set_project("AdversityFramework")
set_version("0.1.0")

set_defaultplat("windows")  -- otherwise xmake picks MinGW when run from Git Bash
set_arch("x64")
set_languages("c++23")
set_warnings("allextra")
set_encodings("utf-8")

add_rules("mode.debug", "mode.releasedbg")
set_defaultmode("releasedbg")

add_requires("yaml-cpp", "magic_enum", "minhook")

target("AdversityFramework")
    add_rules("commonlibsse-ng.plugin", {
        name = "AdversityFramework",
        author = "",  -- fill in
        description = "Framework for context-driven adversity events"
    })

    add_packages("yaml-cpp", "magic_enum", "minhook")

    add_files("src/**.cpp")
    add_headerfiles("src/**.h")
    add_includedirs("src")
    set_pcxxheader("src/PCH.h")
