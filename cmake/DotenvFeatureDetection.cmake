include(CheckCXXSourceCompiles)

function(dotenv_detect_cpp23_features)
    set(CMAKE_CXX_STANDARD 23)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    set(CMAKE_CXX_EXTENSIONS OFF)
    check_cxx_source_compiles([=[
        #include <expected>
        int main() {
            std::expected<int, int> value = 1;
            return *value;
        }
    ]=] DOTENV_HAS_CPP23_EXPECTED)
endfunction()
