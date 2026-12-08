#include "../src/ergopw-internal.h"

#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/random.h>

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

static void check_generation(const ergopw_model *model, size_t length, int default_profile)
{
    char password[ERGOPW_MAX_LENGTH + 2];
    memset(password, '!', sizeof(password));
    consumed = 0;
    assert(ergopw_model_generate(model, password, length + 1, length) == 0);
    assert(consumed == (length - 1) * sizeof(entropy[0]));
    assert(password[length] == '\0' && password[length + 1] == '!');
    for (size_t i = 0; i < length; ++i)
        assert(password[i] >= 'a' && password[i] <= 'z');

    size_t pair = (size_t)(password[0] - 'a') * 26 + (size_t)(password[1] - 'a');
    check_endpoint(model->start, pair, entropy[0]);
    for (size_t i = 2; i < length; ++i) {
        size_t letter = (size_t)(password[i] - 'a');
        check_endpoint(model->next[pair], letter, entropy[i - 1]);
        pair = pair % 26 * 26 + letter;
    }
    if (default_profile) {
        char plain[ERGOPW_MAX_LENGTH + 1];
        consumed = 0;
        assert(ergopw_generate(plain, sizeof(plain), length) == 0);
        assert(strcmp(plain, password) == 0);
    }
}

/* The independent Python reference consumes little-endian uint32 endpoints. */
static void write_cdf(const uint32_t *ends, size_t count)
{
    unsigned char bytes[4 * PAIRS];
    for (size_t i = 0; i < count; ++i)
        for (size_t b = 0; b < 4; ++b)
            bytes[4 * i + b] = (unsigned char)(ends[i] >> (8 * b));
    assert(fwrite(bytes, 4, count, stdout) == count);
}

static void dump_profiles(void)
{
    for (unsigned int k = 0; k <= ERGOPW_MAX_COMFORT; ++k) {
        ergopw_model *none = ergopw_model_create(k, ERGOPW_CAP_NONE);
        ergopw_model *start = ergopw_model_create(k, ERGOPW_CAP_START);
        ergopw_model *next = ergopw_model_create(k, ERGOPW_CAP_NEXT);
        ergopw_model *both = ergopw_model_create(k, ERGOPW_CAP_BOTH);
        assert(none && start && next && both);
        assert(memcmp(start->start, both->start, sizeof(start->start)) == 0);
        assert(memcmp(start->next, none->next, sizeof(start->next)) == 0);
        assert(memcmp(next->start, none->start, sizeof(next->start)) == 0);
        assert(memcmp(next->next, both->next, sizeof(next->next)) == 0);
        write_cdf(none->start, PAIRS);
        write_cdf(both->start, PAIRS);
        for (size_t pair = 0; pair < PAIRS; ++pair) {
            if (none->next[pair][LETTERS - 1] > 0) {
                write_cdf(none->next[pair], LETTERS);
                write_cdf(both->next[pair], LETTERS);
            }
        }
        ergopw_model_free(none);
        ergopw_model_free(start);
        ergopw_model_free(next);
        ergopw_model_free(both);
    }
    assert(fflush(stdout) == 0);
}

int main(int argc, char **argv)
{
    if (argc == 2 && strcmp(argv[1], "--dump-profiles") == 0) {
        dump_profiles();
        return 0;
    }
    assert(argc == 1);
    assert(ergopw_model_create(201, ERGOPW_CAP_NONE) == NULL && errno == EINVAL);
    assert(ergopw_model_create(100, (enum ergopw_caps)4) == NULL && errno == EINVAL);
    assert(ergopw_model_create(100, (enum ergopw_caps)-1) == NULL && errno == EINVAL);
    ergopw_model_free(NULL);
    ergopw_model *model = ergopw_model_create(ERGOPW_DEFAULT_COMFORT, ERGOPW_CAP_NONE);
    assert(model);
    char buffer[ERGOPW_MAX_LENGTH + 1] = "untouched";
    assert(ergopw_model_generate(NULL, buffer, sizeof(buffer), 22) == -1 && errno == EINVAL);
    assert(ergopw_model_generate(model, buffer, 1, 22) == -1 && errno == ERANGE);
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
    check_generation(model, ERGOPW_MIN_LENGTH, 1);
    memset(entropy, 0xff, sizeof(entropy));
    check_generation(model, ERGOPW_MAX_LENGTH, 1);
    for (size_t i = 0; i < ERGOPW_DEFAULT_LENGTH - 1; ++i)
        entropy[i] = (uint16_t)(3907 * i);
    for (size_t i = 0; i < 26 * 26; ++i) {
        if (model->start[i] < TICKS) {
            entropy[0] = (uint16_t)model->start[i];
            check_generation(model, ERGOPW_DEFAULT_LENGTH, 1);
        }
        uint32_t first_tick = i == 0 ? 0 : model->start[i - 1];
        if (first_tick == model->start[i])
            continue;
        entropy[0] = (uint16_t)first_tick;
        for (size_t c = 0; c < LETTERS; ++c) {
            uint32_t end = model->next[i][c];
            if (end > 0) {
                entropy[1] = (uint16_t)(end - 1);
                check_generation(model, ERGOPW_MIN_LENGTH, 1);
            }
            if (end < TICKS) {
                entropy[1] = (uint16_t)end;
                check_generation(model, ERGOPW_MIN_LENGTH, 1);
            }
        }
    }
    ergopw_model_free(model);
    for (int caps = ERGOPW_CAP_NONE; caps <= ERGOPW_CAP_BOTH; ++caps) {
        model = ergopw_model_create(137, (enum ergopw_caps)caps);
        assert(model);
        check_generation(model, ERGOPW_MAX_LENGTH, 0);
        ergopw_model_free(model);
    }
    return 0;
}
