# Changes from 3.50 to 3.60

Each entry describes what a change brings. The linked pull requests hold the details, the API changes and the usage examples.

## Required application changes

### Request the compiled Boost libraries that your project links

This concerns projects that add openDAQ as a CMake subdirectory and use the Boost that it fetches. openDAQ no longer compiles Boost.Locale, Boost.ProgramOptions and Boost.Serialization. `Boost::locale` and `Boost::serialization` provide only the headers, so code that needs the compiled library fails to link, and `Boost::program_options` doesn't exist. To link one of them, request it before adding openDAQ:

```cmake
set_property(GLOBAL APPEND PROPERTY OPENDAQ_REQUIRED_BOOST_COMPONENTS locale program_options)
add_subdirectory(openDAQ)
```
