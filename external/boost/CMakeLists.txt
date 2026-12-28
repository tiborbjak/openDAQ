opendaq_ignore_compiler_warnings()
opendaq_complete_boost_dependency()

# Provides Boost::<NAME> with only the headers of a library that is not a required component, and so is not compiled.
# The remaining arguments are the Boost libraries its headers include.
function(opendaq_add_boost_header_library NAME)
    if (TARGET Boost::${NAME})
        return()
    endif()

    if (NOT TARGET boost_headers)
        # An installed Boost keeps the headers of all libraries in one directory.
        add_library(Boost::${NAME} ALIAS Boost::headers)
        return()
    endif()

    get_target_property(BOOST_HEADERS_DIR boost_headers SOURCE_DIR)
    get_filename_component(BOOST_LIBS_DIR "${BOOST_HEADERS_DIR}" DIRECTORY)

    add_library(boost_${NAME} INTERFACE)
    add_library(Boost::${NAME} ALIAS boost_${NAME})
    target_include_directories(boost_${NAME} SYSTEM INTERFACE "${BOOST_LIBS_DIR}/${NAME}/include")

    list(TRANSFORM ARGN PREPEND Boost:: OUTPUT_VARIABLE DEPENDENCIES)
    target_link_libraries(boost_${NAME} INTERFACE ${DEPENDENCIES})
endfunction()

opendaq_add_boost_header_library(locale assert config iterator)
opendaq_add_boost_header_library(serialization
    array assert config core detail integer io iterator move mpl optional predef preprocessor
    smart_ptr spirit static_assert type_traits unordered utility variant
)

if (TARGET daq::boost_headers)
    target_link_libraries(daq::boost_headers INTERFACE Boost::locale)
endif()
