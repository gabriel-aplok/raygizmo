set_project("raygizmo")
set_version("0.1.0")
set_license("zlib")
set_description("Transform gizmos for raylib")
set_languages("c99")

add_rules("mode.debug", "mode.release")

target("raygizmo")
    set_kind("headeronly")
    add_headerfiles("raygizmo.h")
    add_includedirs(".", { public = true })
    add_links("raylib", "SDL2", "GL", "m", "pthread", "dl", "rt", { public = true })

target("demo")
    set_kind("binary")
    set_default(true)
    add_files("demo/main.c")
    add_deps("raygizmo")

target("tests")
    set_kind("binary")
    add_files("tests/test_raygizmo.c")
    add_deps("raygizmo")

target("drag_tests")
    set_kind("binary")
    add_files("tests/test_drag.c")
    add_deps("raygizmo")
