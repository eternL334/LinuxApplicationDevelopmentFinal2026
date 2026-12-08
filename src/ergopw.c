#include "ergopw-internal.h"

#include <errno.h>
#include <stdlib.h>
#include <sys/random.h>

#include "model.inc"

struct remainder {
    uint64_t value;
    size_t index;
};

static int largest_first(const void *left, const void *right)
{
    const struct remainder *a = left;
    const struct remainder *b = right;
    if (a->value != b->value)
        return a->value > b->value ? -1 : 1;
    return (a->index > b->index) - (a->index < b->index);
}

/* Saturate large shares, then round the remaining shares by largest
 * remainder. The model builder verifies that each row sum is below 2^48,
 * so multiplying a weight or row sum by 65536 fits uint64_t. */
static void build_distribution(const uint64_t coeffs[][2], size_t count,
                               unsigned int comfort, uint32_t cap, uint32_t *ends)
{
    uint64_t weights[count];
    uint64_t total = 0;
    uint32_t remaining = TICKS;
    for (size_t i = 0; i < count; ++i) {
        weights[i] = coeffs[i][0] + comfort * coeffs[i][1];
        total += weights[i];
        ends[i] = 0;
    }
    if (total == 0)
        return; /* No password can reach this pair. */

    while (remaining > 0) {
        uint32_t round_ticks = remaining;
        uint64_t round_total = total;
        for (size_t i = 0; i < count; ++i) {
            if (round_ticks * weights[i] >= cap * round_total) {
                ends[i] = cap;
                remaining -= cap;
                total -= weights[i];
                weights[i] = 0;
            }
        }
        if (remaining == round_ticks)
            break;
    }

    if (remaining > 0) {
        struct remainder remainders[count];
        size_t used = 0;
        uint32_t leftover = remaining;
        for (size_t i = 0; i < count; ++i) {
            if (weights[i] == 0)
                continue;
            uint64_t numerator = remaining * weights[i];
            ends[i] = (uint32_t)(numerator / total);
            leftover -= ends[i];
            remainders[used++] = (struct remainder){numerator % total, i};
        }
        if (leftover > 0) {
            qsort(remainders, used, sizeof(*remainders), largest_first);
            for (size_t i = 0; i < leftover; ++i)
                ++ends[remainders[i].index];
        }
    }
    for (size_t i = 1; i < count; ++i)
        ends[i] += ends[i - 1];
}

ergopw_model *ergopw_model_create(unsigned int comfort_hundredths, enum ergopw_caps caps)
{
    if (comfort_hundredths > ERGOPW_MAX_COMFORT || (unsigned int)caps > ERGOPW_CAP_BOTH) {
        errno = EINVAL;
        return NULL;
    }
    ergopw_model *model = malloc(sizeof(*model));
    if (model == NULL)
        return NULL;

    uint32_t start_cap = (caps & ERGOPW_CAP_START) ? TICKS / 64 : TICKS;
    uint32_t next_cap = (caps & ERGOPW_CAP_NEXT) ? TICKS / 8 : TICKS;
    build_distribution(ergopw_start_coeffs, PAIRS, comfort_hundredths, start_cap, model->start);
    for (size_t i = 0; i < PAIRS; ++i)
        build_distribution(ergopw_next_coeffs[i], LETTERS, comfort_hundredths, next_cap,
                           model->next[i]);
    return model;
}

void ergopw_model_free(ergopw_model *model)
{
    free(model);
}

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

static int generate(const uint32_t *start, const uint32_t next[][LETTERS],
                    char *out, size_t capacity, size_t length)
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

    size_t pair = draw_index(start, PAIRS, draws[0]);
    out[0] = (char)('a' + pair / LETTERS);
    out[1] = (char)('a' + pair % LETTERS);
    for (size_t i = 2; i < length; ++i) {
        size_t letter = draw_index(next[pair], LETTERS, draws[i - 1]);
        out[i] = (char)('a' + letter);
        pair = (pair % LETTERS) * LETTERS + letter;
    }
    out[length] = '\0';
    return 0;
}

int ergopw_model_generate(const ergopw_model *model, char *out, size_t capacity, size_t length)
{
    if (model == NULL) {
        errno = EINVAL;
        return -1;
    }
    return generate(model->start, model->next, out, capacity, length);
}

int ergopw_generate(char *out, size_t capacity, size_t length)
{
    return generate(ergopw_start, ergopw_next, out, capacity, length);
}
