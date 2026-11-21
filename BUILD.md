# Basic building

Basic building instructions can be found in [README.md](README.md) document.

# Additional building options

The complete list of build options can be found in [CMake-Options.md](CMake-Options.md) document.

## BOOST

If you want to use a **custom BOOST version**:

- Download desired BOOST version (min supported is 1.62.0) from https://sourceforge.net/projects/boost/files/boost-binaries/
- Set cmake parameter `OPENDAQ_ALWAYS_FETCH_BOOST=OFF`

```shell
cmake --preset "x64/gcc/full/debug" -DOPENDAQ_ALWAYS_FETCH_BOOST=OFF"
```

## Sharing fetched dependencies between build directories

Configuring a new build directory downloads every fetched dependency again.
To download each dependency once and reuse it in every build directory and worktree,
set `OPENDAQ_FETCH_CACHE_DIR` to a cache directory, as an environment variable or a CMake variable:

```shell
export OPENDAQ_FETCH_CACHE_DIR=~/.cache/opendaq-fetch
cmake --preset "x64/gcc/full/debug"
```

This works with and without presets.
A project that embeds openDAQ, or that sets `CMAKE_PROJECT_TOP_LEVEL_INCLUDES` itself, has to add `<openDAQ>/cmake/FetchContentCache.cmake` to that variable.

The first configure stores the directory in the CMake variable, which wins over the environment variable from then on.
Pass `-DOPENDAQ_FETCH_CACHE_DIR=<dir>` to change it for an existing build directory,
or `-DOPENDAQ_FETCH_CACHE_DIR=OFF` to turn the cache off. CMake then downloads the dependencies again.

Local changes in a copied dependency are kept.
When its declared version changes or the cache is turned off, a changed copy is renamed to `<source directory>.kept-<n>`, and a warning names it.
Bring the changes over from there, or delete the directory.
To develop a dependency, point `FETCHCONTENT_SOURCE_DIR_<NAME>` at a checkout of your own instead.

Dependencies that an existing build directory has already downloaded without the cache stay as they are, and CMake keeps updating them itself.
Delete their source directories to use the cache for them too.

Only dependencies pinned to a commit, a version tag or a hashed URL are cached; see `cmake/FetchContentCache.cmake`.
The git repositories of the copied sources borrow their objects from the cache.
Delete the cache directory to free its space, and configure again to restore them.

# Compilers

## ARM notes

Build all libs and dependencies with `CMAKE_POSITION_INDEPENDENT_CODE=ON`

Build boost steps:

- Create user-config.jam file in home directory. In the file write: `using gcc : aarch64 : aarch64-linux-gnu-g++`
- Configure with `./bootstrap.sh --prefix=<path>boost_1_69_0-Linux --with-libraries=regex,date_time,filesystem,system`
- Build with `./b2 install -j 2  cxxflags=-fPIC cflags=-fPIC toolset=gcc-aarch64`

## Limitations

When building with GCC < 9, Clang < 11, or AppleClang < 13.1, the renderer module (depends on SFML 3.0) and the CSV recorder module (depends on Arrow/Parquet, also requires a modern toolchain) must be disabled:

```shell
cmake --preset "x64/gcc/full/debug" \
    -DDAQMODULES_REF_FB_MODULE_ENABLE_RENDERER=OFF \
    -DDAQMODULES_BASIC_CSV_RECORDER_MODULE=OFF
```

Python and C# binding generation is not supported on Intel oneAPI (icx) builds and 32-bit Linux builds:

```shell
cmake --preset "x64/gcc/full/debug" \
    -DOPENDAQ_GENERATE_PYTHON_BINDINGS=OFF \
    -DOPENDAQ_GENERATE_CSHARP_BINDINGS=OFF
```
