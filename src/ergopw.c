#include "ergopw.h"

#include <errno.h>
#include <stdint.h>
#include <sys/random.h>

#include "model.inc"

enum { LETTERS = 26, PAIRS = LETTERS * LETTERS };

/* Find the first cumulative endpoint strictly greater than the draw.
 * Equal endpoints represent zero-probability choices. */
static size_t draw_index(const uint32_t *ends, size_t count, uint16_t draw)
{
    size_t low = 0;
    size_t high = count;

    while (low < high) {
        size_t mid = low + (high - low) / 2;
        if (ends[mid] <= draw)
            low = mid + 1;
        else
            high = mid;
    }
    return low;
}

static int fill_random(void *buffer, size_t remaining)
{
    unsigned char *cursor = buffer;
    while (remaining > 0) {
        ssize_t n = getrandom(cursor, remaining, 0);
        if (n < 0) {
            if (errno == EINTR)
                continue;
            return -1;
        }
        if (n == 0) {
            errno = EIO;
            return -1;
        }
        cursor += n;
        remaining -= (size_t)n;
    }
    return 0;
}

int ergopw_generate(char *out, size_t capacity, size_t length)
{
    uint16_t draws[ERGOPW_MAX_LENGTH - 1];
    if (out == NULL || length < ERGOPW_MIN_LENGTH || length > ERGOPW_MAX_LENGTH) {
        errno = EINVAL;
        return -1;
    }
    if (capacity <= length) {
        errno = ERANGE;
        return -1;
    }
    if (fill_random(draws, (length - 1) * sizeof(draws[0])) < 0)
        return -1;

    size_t pair = draw_index(ergopw_start, PAIRS, draws[0]);
    out[0] = (char)('a' + pair / LETTERS);
    out[1] = (char)('a' + pair % LETTERS);
    for (size_t i = 2; i < length; ++i) {
        size_t letter = draw_index(ergopw_next[pair], LETTERS, draws[i - 1]);
        out[i] = (char)('a' + letter);
        pair = (pair % LETTERS) * LETTERS + letter;
    }
    out[length] = '\0';
    return 0;
}
