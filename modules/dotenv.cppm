module;

#include "dotenv.hpp"

export module dotenv;

export namespace dotenv {
using ::dotenv::configuration;
using ::dotenv::dotenv_error;
using ::dotenv::error_policy;
using ::dotenv::load_options;
using ::dotenv::overwrite;
using ::dotenv::parse_backend;
using ::dotenv::parse_limits;
using ::dotenv::process_env_apply;

using ::dotenv::apply_internal_to_process_env;
using ::dotenv::contains;
using ::dotenv::dotenv_values;
using ::dotenv::errc_to_exception;
using ::dotenv::find_dotenv;
using ::dotenv::get;
using ::dotenv::get_or;
using ::dotenv::get_required;
using ::dotenv::has;
using ::dotenv::load;
using ::dotenv::load_dotenv;
using ::dotenv::load_legacy;
using ::dotenv::load_status;
using ::dotenv::load_traditional;
using ::dotenv::load_traditional_legacy;
using ::dotenv::load_traditional_with_status;
using ::dotenv::load_with_status;
using ::dotenv::parse_arithmetic_from_string;
using ::dotenv::parse_values;
using ::dotenv::save;
using ::dotenv::save_to_file;
using ::dotenv::set;
using ::dotenv::try_get;
using ::dotenv::try_value;
using ::dotenv::unset;
using ::dotenv::value;
using ::dotenv::value_or;
using ::dotenv::value_required;
using ::dotenv::write_system_env_from_env_map;

#if DOTENV_HAS_STD_EXPECTED
using ::dotenv::value_expected;
#endif
#ifdef DOTENV_SIMD_ENABLED
using ::dotenv::load_simd_legacy;
#if DOTENV_HAS_STD_EXPECTED
using ::dotenv::load_simd;
#endif
#endif
}

export namespace dotenv::config {
using ::dotenv::config::has_modules;
using ::dotenv::config::has_simd;
using ::dotenv::config::shared;
using ::dotenv::config::version;
using ::dotenv::config::version_major;
using ::dotenv::config::version_minor;
using ::dotenv::config::version_patch;
}

#ifdef DOTENV_SIMD_ENABLED
export namespace dotenv::simd {
using ::dotenv::simd::AVX2_ALIGNMENT;
using ::dotenv::simd::AVX2_VECTOR_SIZE;
using ::dotenv::simd::count_lines_avx2;
using ::dotenv::simd::is_avx2_available;
using ::dotenv::simd::load_simd_mmap;
using ::dotenv::simd::process_lines_avx2;
}
#endif
