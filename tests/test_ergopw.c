#include "ergopw.h"

#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#include <errno.h>
#include <stdint.h>
#include <string.h>
#include <sys/random.h>

#include "../src/model.inc"

/* The test executable supplies getrandom to exercise kernel error paths
 * and exact cumulative-weight boundaries through the public library API. */
static uint16_t entropy[ERGOPW_MAX_LENGTH - 1];
static size_t consumed;
static int interrupt_once;
static int source_error;
static int source_empty;

ssize_t getrandom(void *buffer, size_t size, unsigned int flags)
{
    assert(flags == 0);
    if (interrupt_once) {
        interrupt_once = 0;
        errno = EINTR;
        return -1;
    }
    if (consumed > 0 && source_error) {
        errno = EACCES;
        return -1;
    }
    if (source_empty)
        return 0;
    /* Return odd byte counts to exercise partial 16-bit reads. */
    if (size > 3)
        size = 3;
    assert(consumed + size <= sizeof(entropy));
    memcpy(buffer, (unsigned char *)entropy + consumed, size);
    consumed += size;
    return (ssize_t)size;
}

static void check_endpoint(const uint32_t *ends, size_t index, uint16_t draw)
{
    assert(index == 0 || ends[index - 1] <= draw);
    assert(draw < ends[index]);
}

static void check_generation(size_t length)
{
    char password[ERGOPW_MAX_LENGTH + 2];
    memset(password, '!', sizeof(password));
    consumed = 0;
    assert(ergopw_generate(password, length + 1, length) == 0);
    assert(consumed == (length - 1) * sizeof(entropy[0]));
    assert(password[length] == '\0' && password[length + 1] == '!');
    for (size_t i = 0; i < length; ++i)
        assert(password[i] >= 'a' && password[i] <= 'z');

    size_t pair = (size_t)(password[0] - 'a') * 26 + (size_t)(password[1] - 'a');
    check_endpoint(ergopw_start, pair, entropy[0]);
    for (size_t i = 2; i < length; ++i) {
        size_t letter = (size_t)(password[i] - 'a');
        check_endpoint(ergopw_next[pair], letter, entropy[i - 1]);
        pair = pair % 26 * 26 + letter;
    }
}

int main(void)
{
    char buffer[ERGOPW_MAX_LENGTH + 1] = "untouched";
    assert(ergopw_generate(NULL, sizeof(buffer), 22) == -1 && errno == EINVAL);
    assert(ergopw_generate(buffer, sizeof(buffer), 7) == -1 && errno == EINVAL);
    assert(ergopw_generate(buffer, sizeof(buffer), SIZE_MAX) == -1 && errno == EINVAL);
    assert(ergopw_generate(buffer, 22, 22) == -1 && errno == ERANGE);
    assert(strcmp(buffer, "untouched") == 0);

    source_error = 1;
    assert(ergopw_generate(buffer, sizeof(buffer), 22) == -1 && errno == EACCES);
    source_error = 0;
    source_empty = 1;
    assert(ergopw_generate(buffer, sizeof(buffer), 22) == -1 && errno == EIO);
    source_empty = 0;
    assert(strcmp(buffer, "untouched") == 0);

    interrupt_once = 1;
    check_generation(ERGOPW_MIN_LENGTH);
    memset(entropy, 0xff, sizeof(entropy));
    check_generation(ERGOPW_MAX_LENGTH);
    for (size_t i = 0; i < ERGOPW_DEFAULT_LENGTH - 1; ++i)
        entropy[i] = (uint16_t)(3907 * i);
    for (size_t i = 0; i < 26 * 26; ++i) {
        if (ergopw_start[i] < 65536) {
            entropy[0] = (uint16_t)ergopw_start[i];
            check_generation(ERGOPW_DEFAULT_LENGTH);
        }
    }
    return 0;
}
