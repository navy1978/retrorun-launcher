include_guard(GLOBAL)

# Older Linux distributions provide pkg-config files without the modern CMake
# imported targets. Prefer the package's target, with a pkg-config fallback.
function(launcher_dependency package target module)
    find_package(${package} QUIET)
    if(NOT TARGET ${target} AND TARGET ${module})
        get_target_property(_imported ${module} IMPORTED)
        if(_imported)
            set_property(TARGET ${module} PROPERTY IMPORTED_GLOBAL TRUE)
        endif()
        add_library(${target} ALIAS ${module})
    endif()
    if(NOT TARGET ${target})
        find_package(PkgConfig REQUIRED)
        pkg_check_modules(${package} REQUIRED IMPORTED_TARGET GLOBAL ${module})
        add_library(${target} ALIAS PkgConfig::${package})
    endif()
endfunction()
