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

/** Default Engram weight in hundredths (1.00). */
#define ERGOPW_DEFAULT_COMFORT 100
/** Maximum Engram weight in hundredths (2.00). */
#define ERGOPW_MAX_COMFORT 200

/** Probability caps for the initial pair and each subsequent letter. */
enum ergopw_caps {
    ERGOPW_CAP_NONE = 0,  /**< Apply neither cap. */
    ERGOPW_CAP_START = 1, /**< Initial pair probability at most 1/64. */
    ERGOPW_CAP_NEXT = 2,  /**< Next letter probability at most 1/8. */
    ERGOPW_CAP_BOTH = 3   /**< Apply both caps. */
};

/** Prepared, immutable probability tables for one set of options. */
typedef struct ergopw_model ergopw_model;

/** Prepare a model for generating any number of passwords.
 * @param comfort_hundredths Engram weight from 0 to 200 inclusive.
 * @param caps Probability caps to apply after weighting.
 * @return A model owned by the caller, or NULL with errno set to EINVAL
 * for an invalid option or ENOMEM for an allocation failure.
 */
ergopw_model *ergopw_model_create(unsigned int comfort_hundredths, enum ergopw_caps caps);

/** Release a model returned by ergopw_model_create(). Accepts NULL. */
void ergopw_model_free(ergopw_model *model);

/** Generate one password of lowercase ASCII letters using Linux getrandom().
 * @param model A prepared model, which may be shared by concurrent calls.
 * @param out Destination for the password and its terminating NUL.
 * @param capacity Available bytes at @p out, including space for the NUL.
 * @param length Number of letters, from ERGOPW_MIN_LENGTH to ERGOPW_MAX_LENGTH.
 * @return 0 on success, or -1 on failure. On failure the destination is
 * untouched and errno is set to EINVAL for a NULL pointer or invalid length,
 * ERANGE for insufficient capacity, or an error from the random source.
 */
int ergopw_model_generate(const ergopw_model *model, char *out, size_t capacity, size_t length);

/** Generate using the default model (comfort 1.00 and ERGOPW_CAP_NONE).
 * Buffer requirements and errors follow ergopw_model_generate().
 */
int ergopw_generate(char *out, size_t capacity, size_t length);

#ifdef __cplusplus
}
#endif

#endif
