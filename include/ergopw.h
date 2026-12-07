/** @file ergopw.h
 * @brief Generate English-like passwords weighted for typing on US QWERTY.
 */
#ifndef ERGOPW_H
#define ERGOPW_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/** Shortest supported password, in ASCII letters. */
#define ERGOPW_MIN_LENGTH 8
/** Longest supported password, in ASCII letters. */
#define ERGOPW_MAX_LENGTH 128
/** Password length used by the command line by default. */
#define ERGOPW_DEFAULT_LENGTH 22

/** Generate one password of lowercase ASCII letters using Linux getrandom().
 * @param out Destination for the password and its terminating NUL.
 * @param capacity Available bytes at @p out, including space for the NUL.
 * @param length Number of letters, from ERGOPW_MIN_LENGTH to ERGOPW_MAX_LENGTH.
 * @return 0 on success, or -1 on failure. On failure the destination is
 * untouched and errno is set to EINVAL for an invalid pointer or length,
 * ERANGE for insufficient capacity, or an error from the random source.
 */
int ergopw_generate(char *out, size_t capacity, size_t length);

#ifdef __cplusplus
}
#endif

#endif
