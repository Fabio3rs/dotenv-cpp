set(DOTENV_PC_INSTALL_DIR "${CMAKE_INSTALL_LIBDIR}/pkgconfig")
set(DOTENV_PC_PREFIX "${CMAKE_INSTALL_PREFIX}")
if(NOT IS_ABSOLUTE "${DOTENV_PC_INSTALL_DIR}")
    file(RELATIVE_PATH _dotenv_pc_up
        "/__dotenv_prefix__/${DOTENV_PC_INSTALL_DIR}" "/__dotenv_prefix__")
    string(REGEX REPLACE "/$" "" _dotenv_pc_up "${_dotenv_pc_up}")
    set(DOTENV_PC_PREFIX "\${pcfiledir}/${_dotenv_pc_up}")
endif()

foreach(kind LIBDIR INCLUDEDIR DATADIR)
    if(IS_ABSOLUTE "${CMAKE_INSTALL_${kind}}")
        set(DOTENV_PC_${kind} "${CMAKE_INSTALL_${kind}}")
    else()
        set(DOTENV_PC_${kind} "\${prefix}/${CMAKE_INSTALL_${kind}}")
    endif()
endforeach()

string(TOLOWER "${DOTENV_LIBRARY_TYPE}" DOTENV_PC_LIBRARY_TYPE)
set(DOTENV_PC_HAS_SIMD no)
if(DOTENV_BUILD_SIMD)
    set(DOTENV_PC_HAS_SIMD yes)
endif()

set(DOTENV_PC_PRIVATE_LIBS "")
foreach(lib IN LISTS DOTENV_CXX_RUNTIME_LIBS CMAKE_THREAD_LIBS_INIT)
    if(IS_ABSOLUTE "${lib}" OR lib MATCHES "^-")
        string(APPEND DOTENV_PC_PRIVATE_LIBS " ${lib}")
    else()
        string(APPEND DOTENV_PC_PRIVATE_LIBS " -l${lib}")
    endif()
endforeach()

configure_file("${CMAKE_CURRENT_LIST_DIR}/dotenv.pc.in"
    "${CMAKE_CURRENT_BINARY_DIR}/pkgconfig/dotenv.pc" @ONLY)
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/pkgconfig/dotenv.pc"
    DESTINATION "${DOTENV_PC_INSTALL_DIR}" COMPONENT development)
