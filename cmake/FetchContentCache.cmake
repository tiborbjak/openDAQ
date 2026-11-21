# Shares the sources populated by FetchContent_MakeAvailable() across build directories.
#
# Enabled by setting OPENDAQ_FETCH_CACHE_DIR, as a CMake variable or as an environment variable, to a directory
# that keeps the cache. Without OPENDAQ_FETCH_CACHE_DIR, this file only protects local changes in earlier copies.
# The CMake variable wins. The environment variable is only read while the CMake variable is empty, and stored in it.
# -DOPENDAQ_FETCH_CACHE_DIR=OFF turns the cache off, whatever the environment says.
#
# This file is included through CMAKE_PROJECT_TOP_LEVEL_INCLUDES, which openDAQ sets when it is the top-level project.
# A project that embeds openDAQ, or that sets CMAKE_PROJECT_TOP_LEVEL_INCLUDES itself, has to include this file there.
#
# The cache intercepts every FetchContent_MakeAvailable() call through a dependency provider.
# A dependency is cached only when its declared source is immutable:
# a URL with a URL_HASH, or a GIT_TAG that is a commit hash or a version tag.
# A version tag has at least three numbers, since names like release-1.2 or v1.14.x are often branches.
# Other dependencies, and those declared with FIND_PACKAGE_ARGS, are populated as usual,
# and so are all dependencies when FETCHCONTENT_FULLY_DISCONNECTED is set.
#
# A cache entry is keyed by a hash of the declared details, with the source and binary directories
# replaced by placeholders, and of the content of every file the details name, such as patches.
# A missing entry is populated (downloaded and patched) into a temporary directory in the cache
# and then renamed into place, so a concurrent configure never sees a partial entry.
# The entry is then copied to the dependency's declared source directory, which the build uses.
# Builds therefore never modify cache entries.
#
# A marker file next to the copy names its entry and holds a fingerprint of the copied files.
# When a copy has to be replaced, by another entry or by FetchContent, and no longer matches its fingerprint,
# it is renamed to <source directory>.kept-<n>, so that local changes are never deleted.
# While the declaration is unchanged, the copy is used as it is.
# Sources that FetchContent has fetched itself stay with FetchContent. Delete them to get a copy from the cache.
#
# Two things are not copied, to keep build directories small:
# - The git objects. The copy is a repository of its own that borrows the objects of the entry (git alternates),
#   since some dependencies derive their version from git. Without a repository, git would describe openDAQ instead.
# - The documentation, tests and examples of the Boost libraries, which are not kept in the entry either.
#
# Entries are never evicted; delete the cache directory to clean it up.
# Git then fails in the copies until the next configure creates the entries again.

if("${OPENDAQ_FETCH_CACHE_DIR}" STREQUAL "")
    set(OPENDAQ_FETCH_CACHE_DIR "$ENV{OPENDAQ_FETCH_CACHE_DIR}"
        CACHE PATH "Directory of the FetchContent cache. OFF turns it off, empty uses the environment variable" FORCE)
endif()

if(OPENDAQ_FETCH_CACHE_DIR)
    file(MAKE_DIRECTORY "${OPENDAQ_FETCH_CACHE_DIR}")
    file(REAL_PATH "${OPENDAQ_FETCH_CACHE_DIR}" _opendaq_fetch_cache_dir EXPAND_TILDE)
    set_property(GLOBAL PROPERTY OPENDAQ_FETCH_CACHE_DIR "${_opendaq_fetch_cache_dir}")
    message(STATUS "FetchContent cache: ${_opendaq_fetch_cache_dir}")
    unset(_opendaq_fetch_cache_dir)
endif()

# Moves the git objects of an entry's sources, including those of submodules, out of the directory that is copied.
function(_opendaq_fetch_cache_split_git_objects entry)
    file(GLOB_RECURSE paths LIST_DIRECTORIES true RELATIVE "${entry}/src/.git" "${entry}/src/.git/*")
    list(FILTER paths INCLUDE REGEX "(^|/)objects$")
    foreach(path IN LISTS paths)
        if(IS_DIRECTORY "${entry}/src/.git/${path}" AND EXISTS "${entry}/src/.git/${path}/../HEAD")
            cmake_path(GET path PARENT_PATH parent)
            file(MAKE_DIRECTORY "${entry}/git/${parent}")
            file(RENAME "${entry}/src/.git/${path}" "${entry}/git/${path}")
            file(APPEND "${entry}/git/object-dirs.txt" "${path}\n")
        endif()
    endforeach()
endfunction()

# Sets outFingerprint to a hash of the paths and contents of all files in dir.
# It includes the git directory, where commits and stashes add files. Only the files that git status
# and running Python scripts write are left out.
function(_opendaq_fetch_cache_get_fingerprint dir outFingerprint)
    file(GLOB_RECURSE paths LIST_DIRECTORIES false RELATIVE "${dir}" "${dir}/*")
    list(FILTER paths EXCLUDE REGEX "(^|/)__pycache__/|(^|/)[.]git/(.*/)?index$")
    set(hash "")
    foreach(path IN LISTS paths)
        set(content "")
        if(IS_SYMLINK "${dir}/${path}")
            file(READ_SYMLINK "${dir}/${path}" content)
        elseif(EXISTS "${dir}/${path}")  # a list splits names that contain a semicolon
            file(SHA256 "${dir}/${path}" content)
        endif()
        string(SHA256 hash "${hash}${path}\n${content}")  # collecting the text first takes quadratic time
    endforeach()
    set(${outFingerprint} "${hash}" PARENT_SCOPE)
endfunction()

# Sets outEntry to the cache entry of contentName after creating it if it is missing,
# or to "" when the cache is off or the dependency is not cacheable.
function(_opendaq_fetch_cache_get_entry contentName details outEntry)
    set(${outEntry} "" PARENT_SCOPE)
    string(TOLOWER "${contentName}" nameLower)

    get_property(cacheDir GLOBAL PROPERTY OPENDAQ_FETCH_CACHE_DIR)
    if(NOT cacheDir)
        return()
    endif()

    cmake_parse_arguments(ARG
        ""
        "GIT_REPOSITORY;GIT_TAG;URL_HASH;URL_MD5;DOWNLOAD_COMMAND;SVN_REPOSITORY;HG_REPOSITORY;CVS_REPOSITORY"
        "URL"
        ${details})

    if("FIND_PACKAGE_ARGS" IN_LIST details OR FETCHCONTENT_TRY_FIND_PACKAGE_MODE STREQUAL "ALWAYS")
        return()
    endif()
    if(ARG_DOWNLOAD_COMMAND OR ARG_SVN_REPOSITORY OR ARG_HG_REPOSITORY OR ARG_CVS_REPOSITORY)
        return()
    endif()

    if(ARG_GIT_REPOSITORY)
        if(NOT ARG_GIT_TAG MATCHES "^[0-9a-f]+$|^(apache-arrow-)?v?[0-9]+[.][0-9]+[.][0-9]+([-+._][0-9A-Za-z]+)*$")
            return()
        endif()
        if(ARG_GIT_TAG MATCHES "^[0-9a-f]+$")
            string(LENGTH "${ARG_GIT_TAG}" tagLength)
            if(tagLength LESS 7)
                return()
            endif()
        endif()
    elseif(ARG_URL)
        if(NOT ARG_URL_HASH AND NOT ARG_URL_MD5)
            return()
        endif()
    else()
        return()
    endif()

    # The populated content doesn't depend on where it is placed, nor on how it is added to the build.
    set(dirKeywords SOURCE_DIR BINARY_DIR SUBBUILD_DIR DOWNLOAD_DIR)
    set(dropKeywords EXCLUDE_FROM_ALL SYSTEM OVERRIDE_FIND_PACKAGE)
    set(populateDetails)
    set(keyText "${nameLower}\nentry layout 2")  # change the number with the layout, so that old entries aren't used
    set(skipNext FALSE)
    foreach(item IN LISTS details)
        if(skipNext)
            set(skipNext FALSE)
            continue()
        endif()
        if(item IN_LIST dirKeywords)
            set(skipNext TRUE)
            continue()
        endif()
        if(item IN_LIST dropKeywords)
            continue()
        endif()
        list(APPEND populateDetails "${item}")

        string(REPLACE "${CMAKE_BINARY_DIR}" "<binary>" normalized "${item}")
        string(REPLACE "${CMAKE_SOURCE_DIR}" "<source>" normalized "${normalized}")
        string(APPEND keyText "\n${normalized}")

        string(REGEX REPLACE "[|=]" ";" parts "${item}")
        foreach(part IN LISTS parts)
            if(IS_ABSOLUTE "${part}" AND EXISTS "${part}" AND NOT IS_DIRECTORY "${part}")
                file(SHA256 "${part}" fileHash)
                string(APPEND keyText "\n${fileHash}")
            endif()
        endforeach()
    endforeach()

    string(SHA256 key "${keyText}")
    string(SUBSTRING "${key}" 0 24 key)
    set(entry "${cacheDir}/${nameLower}-${key}")

    if(NOT IS_DIRECTORY "${entry}")
        string(RANDOM LENGTH 8 suffix)
        set(tmpDir "${cacheDir}/.tmp-${nameLower}-${key}-${suffix}")
        set(workDir "${CMAKE_BINARY_DIR}/_deps/fetch-cache/${nameLower}")
        file(REMOVE_RECURSE "${workDir}")

        set(populateArgs)
        foreach(item IN LISTS populateDetails)
            string(APPEND populateArgs " [==[${item}]==]")
        endforeach()

        message(STATUS "FetchContent cache: populating ${contentName}")
        cmake_language(EVAL CODE "
            FetchContent_Populate([==[${contentName}]==]
                SOURCE_DIR   [==[${tmpDir}/src]==]
                BINARY_DIR   [==[${workDir}/build]==]
                SUBBUILD_DIR [==[${workDir}/subbuild]==]
                ${populateArgs})
        ")
        file(REMOVE_RECURSE "${workDir}")

        _opendaq_fetch_cache_split_git_objects("${tmpDir}")
        if(nameLower STREQUAL "boost")
            file(GLOB unusedDirs "${tmpDir}/src/libs/*/doc" "${tmpDir}/src/libs/*/test" "${tmpDir}/src/libs/*/example*")
            file(REMOVE_RECURSE ${unusedDirs})
        endif()

        # Fails when a concurrent configure has created the entry first, since a directory isn't replaced by a rename.
        file(RENAME "${tmpDir}" "${entry}" RESULT renameResult)
        if(NOT renameResult EQUAL 0)
            file(REMOVE_RECURSE "${tmpDir}")
            if(NOT IS_DIRECTORY "${entry}")
                message(FATAL_ERROR "FetchContent cache: cannot create ${entry}: ${renameResult}")
            endif()
        endif()
    endif()

    set(${outEntry} "${entry}" PARENT_SCOPE)
endfunction()

# Sets outSourceDir to the declared source directory of contentName after filling it from the cache,
# or to "" when FetchContent has to populate it.
function(_opendaq_fetch_cache_prepare contentName details outSourceDir)
    set(${outSourceDir} "" PARENT_SCOPE)
    string(TOLOWER "${contentName}" nameLower)

    FetchContent_GetProperties(${contentName})
    if(${nameLower}_POPULATED OR FETCHCONTENT_FULLY_DISCONNECTED)
        return()
    endif()

    cmake_parse_arguments(ARG "" "SOURCE_DIR;SUBBUILD_DIR" "" ${details})
    if(ARG_SOURCE_DIR)
        set(sourceDir "${ARG_SOURCE_DIR}")
    else()
        set(sourceDir "${FETCHCONTENT_BASE_DIR}/${nameLower}-src")
    endif()

    if(ARG_SUBBUILD_DIR)
        set(subbuildDir "${ARG_SUBBUILD_DIR}")
    else()
        set(subbuildDir "${FETCHCONTENT_BASE_DIR}/${nameLower}-subbuild")
    endif()
    cmake_path(ABSOLUTE_PATH sourceDir BASE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
    cmake_path(ABSOLUTE_PATH subbuildDir BASE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
    set(stampDir "${CMAKE_BINARY_DIR}/CMakeFiles/fc-stamp/${nameLower}")

    set(marker "${sourceDir}.fetch-cache")
    set(markerLines "")
    if(EXISTS "${marker}")
        file(STRINGS "${marker}" markerLines)
    elseif(EXISTS "${sourceDir}" AND (EXISTS "${subbuildDir}" OR EXISTS "${stampDir}"))
        return()  # FetchContent has fetched these sources
    endif()
    list(POP_FRONT markerLines copiedEntry copiedFingerprint)

    _opendaq_fetch_cache_get_entry("${contentName}" "${details}" entry)
    if(NOT entry AND NOT EXISTS "${marker}")
        return()
    endif()

    if("${copiedEntry}" STREQUAL "${entry}" AND EXISTS "${sourceDir}")
        if(EXISTS "${sourceDir}/.git/HEAD" AND EXISTS "${entry}/src/.git/HEAD")
            file(READ "${sourceDir}/.git/HEAD" head)
            file(READ "${entry}/src/.git/HEAD" declaredHead)
            if(NOT "${head}" STREQUAL "${declaredHead}")
                message(WARNING "FetchContent cache: ${sourceDir} has another commit or branch checked out than "
                                "${contentName} declares, and is used as it is. Delete it to get the declared sources.")
            endif()
        endif()
        set(${outSourceDir} "${sourceDir}" PARENT_SCOPE)
        return()
    endif()

    # The copy is completed next to the sources, so that an interrupted configure doesn't leave partial sources.
    set(newDir "${sourceDir}.fc-new")
    set(oldDir "${sourceDir}.fc-old")
    file(REMOVE_RECURSE "${newDir}" "${oldDir}")

    if(entry)
        message(STATUS "FetchContent cache: using ${entry} for ${contentName}")
        file(MAKE_DIRECTORY "${newDir}")

        # The copies get the current time as their timestamps, as a fresh download would,
        # so that a build directory switched to other content rebuilds it.
        find_program(OPENDAQ_FETCH_CACHE_CP cp)
        mark_as_advanced(OPENDAQ_FETCH_CACHE_CP)
        if(OPENDAQ_FETCH_CACHE_CP AND NOT WIN32)
            execute_process(
                COMMAND "${OPENDAQ_FETCH_CACHE_CP}" -R "${entry}/src/." "${newDir}"
                RESULT_VARIABLE copyResult)
            if(NOT copyResult EQUAL 0)
                message(FATAL_ERROR "FetchContent cache: cannot copy ${entry} to ${newDir}")
            endif()
        else()
            file(COPY "${entry}/src/" DESTINATION "${newDir}")
            file(GLOB_RECURSE copiedFiles LIST_DIRECTORIES false "${newDir}/*")
            if(copiedFiles)
                file(TOUCH_NOCREATE ${copiedFiles})
            endif()
        endif()

        if(EXISTS "${entry}/git/object-dirs.txt")
            file(STRINGS "${entry}/git/object-dirs.txt" objectDirs)
            foreach(objectDir IN LISTS objectDirs)
                file(WRITE "${newDir}/.git/${objectDir}/info/alternates" "${entry}/git/${objectDir}\n")
            endforeach()
        endif()

        _opendaq_fetch_cache_get_fingerprint("${newDir}" newFingerprint)
    endif()

    if(EXISTS "${sourceDir}")
        _opendaq_fetch_cache_get_fingerprint("${sourceDir}" fingerprint)
        if(NOT "${fingerprint}" STREQUAL "${copiedFingerprint}")
            set(number 1)
            while(EXISTS "${sourceDir}.kept-${number}")
                math(EXPR number "${number} + 1")
            endwhile()
            set(oldDir "${sourceDir}.kept-${number}")
            message(WARNING "FetchContent cache: the sources of ${contentName} are replaced, but may have local changes. "
                            "The old sources are kept in\n  ${oldDir}\nDelete that directory if you don't need them.")
        endif()
        file(RENAME "${sourceDir}" "${oldDir}")
    endif()

    # FetchContent's own stamps describe the replaced sources. With them, it would take the copy for those later.
    file(REMOVE_RECURSE "${subbuildDir}" "${stampDir}")
    if(entry)
        file(WRITE "${marker}" "${entry}\n${newFingerprint}\n")
        file(RENAME "${newDir}" "${sourceDir}")
        set(${outSourceDir} "${sourceDir}" PARENT_SCOPE)
    else()
        file(REMOVE "${marker}")
    endif()
    file(REMOVE_RECURSE "${sourceDir}.fc-old")
endfunction()

# A macro, so that the dependency's add_subdirectory() runs in the scope of the FetchContent_MakeAvailable() caller.
macro(_opendaq_fetch_cache_provide method contentName)
    _opendaq_fetch_cache_prepare("${contentName}" "${ARGN}" _opendaq_fetch_cache_src_${contentName})
    if(_opendaq_fetch_cache_src_${contentName})
        string(TOUPPER "${contentName}" _opendaq_fetch_cache_upper_${contentName})
        set(FETCHCONTENT_SOURCE_DIR_${_opendaq_fetch_cache_upper_${contentName}} "${_opendaq_fetch_cache_src_${contentName}}")
        FetchContent_MakeAvailable(${contentName})
        # FetchContent has copied the variable into the cache, where it would skip the provider on the next configure.
        set(FETCHCONTENT_SOURCE_DIR_${_opendaq_fetch_cache_upper_${contentName}} ""
            CACHE PATH "When not empty, overrides where to find pre-populated content for ${contentName}" FORCE)
        unset(FETCHCONTENT_SOURCE_DIR_${_opendaq_fetch_cache_upper_${contentName}})
        unset(_opendaq_fetch_cache_upper_${contentName})
    endif()
    unset(_opendaq_fetch_cache_src_${contentName})
endmacro()

cmake_language(SET_DEPENDENCY_PROVIDER _opendaq_fetch_cache_provide
               SUPPORTED_METHODS FETCHCONTENT_MAKEAVAILABLE_SERIAL)
