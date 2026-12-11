cmake_minimum_required(VERSION 3.18)

function(run)
    execute_process(COMMAND ${ARGV}
        RESULT_VARIABLE status OUTPUT_VARIABLE output ERROR_VARIABLE errors)
    if(NOT status EQUAL 0)
        message(FATAL_ERROR "Command failed (${status}): ${ARGV}\n${output}\n${errors}")
    endif()
    set(output "${output}" PARENT_SCOPE)
endfunction()

file(REMOVE_RECURSE "${BUILD}/tests/installed-consumer")
set(work "${BUILD}/tests/installed-consumer")
set(prefix "${work}/relocated")
file(MAKE_DIRECTORY "${work}/src")
file(COPY "${SOURCE}/tests/consumers/" DESTINATION "${work}/src")

set(config_arg)
set(ctest_config_arg)
set(ctest_required_arg)
if(CMAKE_VERSION VERSION_GREATER_EQUAL 3.26)
    set(ctest_required_arg --no-tests=error)
endif()
if(CONFIG)
    set(config_arg --config "${CONFIG}")
    set(ctest_config_arg -C "${CONFIG}")
endif()
run("${CMAKE_COMMAND}" --install "${BUILD}" --prefix "${work}/prefix" ${config_arg})
file(RENAME "${work}/prefix" "${prefix}")

set(common
    -S "${work}/src" -G "${GENERATOR}"
    "-DCMAKE_BUILD_TYPE=${CONFIG}"
    "-DCMAKE_C_COMPILER=${CC}"
    "-DCMAKE_CXX_COMPILER=${CXX}"
    "-DCMAKE_C_FLAGS=${C_FLAGS}"
    "-DCMAKE_CXX_FLAGS=${CXX_FLAGS}"
    "-DCMAKE_PREFIX_PATH=${prefix}")
if(PLATFORM)
    list(APPEND common -A "${PLATFORM}")
endif()
if(TOOLSET)
    list(APPEND common -T "${TOOLSET}")
endif()
if(CMAKE_HOST_WIN32)
    set(ENV{PATH} "${prefix}/bin;$ENV{PATH}")
endif()

run("${CMAKE_COMMAND}" ${common} -B "${work}/build"
    "-DDOTENV_CONSUMER_MODULES=${MODULES}"
    "-DDOTENV_CONSUMER_EXPECTED=${EXPECTED}")
run("${CMAKE_COMMAND}" --build "${work}/build" ${config_arg})
run("${CMAKE_COMMAND}" -E chdir "${work}/build" "${CTEST}"
    ${ctest_config_arg} --output-on-failure ${ctest_required_arg})

run("${CMAKE_COMMAND}" ${common} -B "${work}/build-c"
    -DDOTENV_CONSUMER_C_ONLY=ON)
run("${CMAKE_COMMAND}" --build "${work}/build-c" ${config_arg})
run("${CMAKE_COMMAND}" -E chdir "${work}/build-c" "${CTEST}"
    ${ctest_config_arg} --output-on-failure ${ctest_required_arg})

if(NOT MODULES)
    execute_process(COMMAND "${CMAKE_COMMAND}" ${common} -B "${work}/negative"
        -DDOTENV_CONSUMER_MODULES=ON
        RESULT_VARIABLE status OUTPUT_VARIABLE output ERROR_VARIABLE errors)
    if(status EQUAL 0 OR NOT errors MATCHES "was built without modules")
        message(FATAL_ERROR "Expected the missing module diagnostic.\n${output}\n${errors}")
    endif()
endif()

if(CMAKE_HOST_WIN32)
    # execute_process requires a native executable. Strawberry Perl puts
    # an extensionless pkg-config script on PATH on GitHub Windows runners.
    find_program(pkg_config NAMES pkgconf.exe pkg-config.exe)
else()
    find_program(pkg_config NAMES pkg-config pkgconf)
endif()
if(pkg_config)
    set(ENV{PKG_CONFIG_PATH} "${prefix}/${LIBDIR}/pkgconfig")
    run("${pkg_config}" --exists dotenv)
    run("${pkg_config}" --modversion dotenv)
    string(STRIP "${output}" found_version)
    if(NOT found_version STREQUAL VERSION)
        message(FATAL_ERROR "Incorrect pkg-config version: ${found_version}")
    endif()

    run("${pkg_config}" --cflags dotenv)
    separate_arguments(includes NATIVE_COMMAND "${output}")
    run("${pkg_config}" --libs dotenv)
    separate_arguments(shared_libs NATIVE_COMMAND "${output}")
    run("${pkg_config}" --static --libs dotenv)
    separate_arguments(static_libs NATIVE_COMMAND "${output}")
    if(NOT CMAKE_HOST_WIN32)
        separate_arguments(cc_flags NATIVE_COMMAND "${C_FLAGS}")
        separate_arguments(cxx_flags NATIVE_COMMAND "${CXX_FLAGS}")
        set(libs ${static_libs})
        if(SHARED)
            set(libs ${shared_libs})
        endif()
        set(rpath "-Wl,-rpath,${prefix}/${LIBDIR}")
        run("${CC}" ${cc_flags} ${includes} "${work}/src/c_main.c"
            ${libs} "${rpath}" -o "${work}/pc-c")
        run("${work}/pc-c")
        run("${CXX}" ${cxx_flags} -std=c++20 ${includes}
            "${work}/src/header_main.cpp" ${libs} "${rpath}" -o "${work}/pc-cxx")
        run("${work}/pc-cxx")
    endif()

    run("${pkg_config}" --variable=has_modules dotenv)
    string(STRIP "${output}" has_modules)
    if(MODULES)
        if(NOT has_modules STREQUAL "yes")
            message(FATAL_ERROR "Module installation must announce modules")
        endif()
        run("${pkg_config}" --variable=cxx_modules_manifest dotenv)
        string(STRIP "${output}" manifest)
        run("${pkg_config}" --variable=cxx_module_dotenv dotenv)
        string(STRIP "${output}" interface)

        function(check_manifest json valid)
            string(JSON name ERROR_VARIABLE error GET "${json}" modules 0 logical-name)
            string(JSON path ERROR_VARIABLE path_error GET "${json}" modules 0 source-path)
            string(JSON include ERROR_VARIABLE include_error GET
                "${json}" modules 0 local-arguments include-directories 0)
            get_filename_component(directory "${manifest}" DIRECTORY)
            get_filename_component(path "${path}" ABSOLUTE BASE_DIR "${directory}")
            get_filename_component(include "${include}" ABSOLUTE BASE_DIR "${directory}")
            get_filename_component(interface "${interface}" ABSOLUTE)
            set(good OFF)
            if(NOT error AND NOT path_error AND NOT include_error AND
               name STREQUAL "dotenv" AND path STREQUAL interface AND
               EXISTS "${path}" AND EXISTS "${include}/dotenv.hpp")
                set(good ON)
            endif()
            if(NOT good STREQUAL valid)
                message(FATAL_ERROR "Manifest validation expected ${valid}, got ${good}")
            endif()
        endfunction()

        file(READ "${manifest}" json)
        check_manifest("${json}" ON)
        string(JSON broken SET "${json}" modules 0 source-path "\"nonexistent.cppm\"")
        check_manifest("${broken}" OFF)
        string(JSON broken REMOVE "${json}" modules 0 local-arguments)
        check_manifest("${broken}" OFF)
    elseif(NOT has_modules STREQUAL "no")
        message(FATAL_ERROR "Conventional package must report has_modules=no")
    endif()
endif()
