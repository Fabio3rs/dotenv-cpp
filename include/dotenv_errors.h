#pragma once

/**
 * @file dotenv_errors.h
 * @brief Error codes shared between C and C++ APIs
 *
 * This header defines error codes that are used by both the C and C++
 * interfaces of the dotenv library. The enum is compatible with both languages.
 */

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Error codes for dotenv operations
 *
 * These error codes are used throughout the dotenv library to indicate
 * the success or failure of operations. Positive values indicate success
 * with additional information (e.g., number of variables loaded).
 * Zero indicates success. Negative values indicate errors.
 */
typedef enum {
    DOTENV_SUCCESS = 0,               /**< Operation completed successfully */
    DOTENV_ERROR_FILE_NOT_FOUND = -1, /**< .env file not found */
    DOTENV_ERROR_PERMISSION_DENIED =
        -2, /**< Permission denied accessing file */
    DOTENV_ERROR_INVALID_FORMAT =
        -3,                          /**< Invalid file format or syntax error */
    DOTENV_ERROR_OUT_OF_MEMORY = -4, /**< Insufficient memory for operation */
    DOTENV_ERROR_INVALID_ARGUMENT =
        -5, /**< Invalid argument passed to function */
    DOTENV_ERROR_BUFFER_TOO_SMALL = -6 /**< Provided buffer is too small */
} dotenv_error_t;

/**
 * @brief Get human-readable error message for error code
 * @param error_code The error code to get message for
 * @return Pointer to null-terminated error message string
 * @note The returned pointer is valid for the lifetime of the program
 */
const char *dotenv_get_error_message(dotenv_error_t error_code);

#ifdef __cplusplus
}
#endif
