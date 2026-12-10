#!/usr/bin/env python3
"""
Conan 1.x recipe for dotenv-cpp library.
High-reliability C++ library for environment variable management.
"""

from os.path import join

from conans import ConanFile, CMake, tools


class DotenvConan(ConanFile):
    """Conan recipe for dotenv-cpp library."""

    name = "dotenv"
    exports = "VERSION"
    license = "MIT"
    author = "dotenv-cpp team"
    url = "https://github.com/yourusername/dotenv-cpp"
    description = "High-performance, thread-safe C++20 library for .env file parsing"
    topics = ("cpp", "environment", "config", "dotenv", "high-performance")

    # Package settings
    settings = "os", "compiler", "build_type", "arch"
    options = {
        "shared": [True, False],
        "fPIC": [True, False],
        "enable_tests": [True, False],
        "enable_benchmarks": [True, False],
        "enable_sanitizers": [True, False]
    }
    default_options = {
        "shared": False,
        "fPIC": True,
        "enable_tests": False,
        "enable_benchmarks": False,
        "enable_sanitizers": False
    }

    generators = "cmake", "cmake_find_package"
    exports_sources = (
        "VERSION", "LICENSE", "README.md", "CMakeLists.txt", "src/*",
        "include/*", "tests/*", "benchmarks/*", "cmake/*", "docs/dotenv-syntax.md",
        "docs/modules.md", "docs/design.md",
    )

    def set_version(self):
        self.version = tools.load(join(self.recipe_folder, "VERSION")).strip()

    def config_options(self):
        """Configure package options based on settings."""
        if self.settings.os == "Windows":
            del self.options.fPIC

    def configure(self):
        """Configure package settings."""
        if self.options.shared:
            del self.options.fPIC

        # C++20 requirement
        if self.settings.compiler.cppstd:
            tools.check_min_cppstd(self, "20")

    def build_requirements(self):
        """Declare build-time dependencies."""
        if self.options.enable_tests:
            self.build_requires("gtest/1.11.0")
        if self.options.enable_benchmarks:
            # Google Benchmark will be fetched by CMake
            pass

    def _cmake(self):
        """Configure CMake build."""
        cmake = CMake(self)

        # Configure options
        cmake.definitions["DOTENV_BUILD_SHARED"] = self.options.shared
        cmake.definitions["DOTENV_INSTALL"] = True
        if self.options.get_safe("fPIC") is not None:
            cmake.definitions["CMAKE_POSITION_INDEPENDENT_CODE"] = self.options.fPIC
        cmake.definitions["DOTENV_ENABLE_TESTS"] = self.options.enable_tests
        cmake.definitions["DOTENV_ENABLE_BENCHMARKS"] = self.options.enable_benchmarks
        cmake.definitions["DOTENV_ENABLE_SANITIZERS"] = self.options.enable_sanitizers

        # Build type specific flags
        if self.settings.build_type == "Release":
            cmake.definitions["CMAKE_BUILD_TYPE"] = "Release"
        elif self.settings.build_type == "Debug":
            cmake.definitions["CMAKE_BUILD_TYPE"] = "Debug"

        cmake.configure()
        return cmake

    def build(self):
        """Build the package."""
        cmake = self._cmake()
        cmake.build()

        # Run tests if enabled
        if self.options.enable_tests:
            cmake.test()

    def package(self):
        """Package the built artifacts."""
        cmake = self._cmake()
        cmake.install()

        # Copy license
        self.copy("LICENSE", dst="licenses")

    def package_info(self):
        """Define package information for consumers."""
        # CMake target names for modern CMake
        self.cpp_info.names["cmake_find_package"] = "dotenv"
        self.cpp_info.names["cmake_find_package_multi"] = "dotenv"

        component = self.cpp_info.components["dotenv_lib"]
        component.libs = ["dotenv"]
        component.includedirs = ["include/dotenv"]
        if self.settings.os in ["Linux", "FreeBSD"]:
            component.system_libs = ["pthread"]
        if self.options.enable_sanitizers:
            component.exelinkflags = ["-fsanitize=address,undefined"]
            component.sharedlinkflags = ["-fsanitize=address,undefined"]
