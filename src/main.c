#include "ergopw.h"

#include <errno.h>
#include <getopt.h>
#include <inttypes.h>
#include <libintl.h>
#include <locale.h>
#include <stdio.h>
#include <string.h>

#define _(msg) gettext(msg)

static void print_help(void)
{
    fputs(_("Usage: ergopw [--length N] [--count N] [--caps[=MODE]] [--comfort K]\n"
            "Generate English-like passwords for the US QWERTY keyboard.\n"
            "\n"
            "  -l, --length N     letters per password (8 to 128, default 22)\n"
            "  -n, --count N      number of passwords (default 1)\n"
            "      --caps[=MODE]  limit the initial pair (start, 1/64), each next letter\n"
            "                     (next, 1/8), both or none (default). --caps means both.\n"
            "      --comfort K    typing-comfort weight from 0 to 2 (default 1, e.g. 0.75)\n"
            "  -h, --help         show this help and exit\n"
            "\n"
            "At K=0, weights come only from corpus frequencies. With 22 letters and K=1,\n"
            "min-entropy is about 17.85 bits by default and at least 66 bits with --caps.\n"), stdout);
}

static int parse_positive(const char *text, uintmax_t *value)
{
    if (text[0] < '0' || text[0] > '9')
        return -1;
    char *end;
    errno = 0;
    uintmax_t n = strtoumax(text, &end, 10);
    if (errno == ERANGE || *end != '\0' || n == 0)
        return -1;
    *value = n;
    return 0;
}

static int parse_caps(const char *mode, enum ergopw_caps *caps)
{
    if (mode == NULL || strcmp(mode, "both") == 0)
        *caps = ERGOPW_CAP_BOTH;
    else if (strcmp(mode, "none") == 0)
        *caps = ERGOPW_CAP_NONE;
    else if (strcmp(mode, "start") == 0)
        *caps = ERGOPW_CAP_START;
    else if (strcmp(mode, "next") == 0)
        *caps = ERGOPW_CAP_NEXT;
    else
        return -1;
    return 0;
}

static int parse_comfort(const char *text, unsigned int *value)
{
    if (*text < '0' || *text > '2')
        return -1;
    unsigned int hundredths = (unsigned int)(*text++ - '0') * 100;
    if (*text == '.') {
        ++text;
        if (*text < '0' || *text > '9')
            return -1;
        hundredths += (unsigned int)(*text++ - '0') * 10;
        if (*text >= '0' && *text <= '9')
            hundredths += (unsigned int)(*text++ - '0');
    }
    if (*text != '\0' || hundredths > ERGOPW_MAX_COMFORT)
        return -1;
    *value = hundredths;
    return 0;
}

static int output_status(void)
{
    if (fflush(stdout) == EOF || ferror(stdout)) {
        fprintf(stderr, _("ergopw: output error: %s\n"), strerror(errno));
        return 1;
    }
    return 0;
}

int main(int argc, char **argv)
{
    enum { OPT_CAPS = 256, OPT_COMFORT };
    static const struct option options[] = {
        { "length", required_argument, NULL, 'l' },
        { "count",  required_argument, NULL, 'n' },
        { "caps", optional_argument, NULL, OPT_CAPS },
        { "comfort", required_argument, NULL, OPT_COMFORT },
        { "help",   no_argument,       NULL, 'h' },
        { NULL,     0,                 NULL, 0 }
    };
    size_t length = ERGOPW_DEFAULT_LENGTH;
    uintmax_t count = 1;
    enum ergopw_caps caps = ERGOPW_CAP_NONE;
    unsigned int comfort = ERGOPW_DEFAULT_COMFORT;
    int opt;

    setlocale(LC_ALL, "");
    bindtextdomain("ergopw", LOCALEDIR);
    textdomain("ergopw");
    opterr = 0;
    while ((opt = getopt_long(argc, argv, "l:n:h", options, NULL)) != -1) {
        uintmax_t n;
        switch (opt) {
        case 'l':
            if (parse_positive(optarg, &n) < 0 ||
                n < ERGOPW_MIN_LENGTH || n > ERGOPW_MAX_LENGTH) {
                fputs(_("ergopw: length must be an integer from 8 to 128\n"), stderr);
                return 2;
            }
            length = (size_t)n;
            break;
        case 'n':
            if (parse_positive(optarg, &count) < 0) {
                fputs(_("ergopw: count must be a positive integer\n"), stderr);
                return 2;
            }
            break;
        case OPT_CAPS:
            if (parse_caps(optarg, &caps) < 0) {
                fputs(_("ergopw: --caps expects none, start, next or both\n"), stderr);
                return 2;
            }
            break;
        case OPT_COMFORT:
            if (parse_comfort(optarg, &comfort) < 0) {
                fputs(_("ergopw: --comfort expects a number from 0 to 2 with up to two decimal places (e.g. 0.75)\n"), stderr);
                return 2;
            }
            break;
        case 'h':
            print_help();
            return output_status();
        default:
            fputs(_("ergopw: invalid option or missing argument (see --help)\n"), stderr);
            return 2;
        }
    }
    if (optind < argc) {
        fputs(_("ergopw: unexpected positional argument (see --help)\n"), stderr);
        return 2;
    }

    ergopw_model *model = ergopw_model_create(comfort, caps);
    if (model == NULL) {
        fprintf(stderr, _("ergopw: cannot create the password model: %s\n"), strerror(errno));
        return 1;
    }
    int status = 0;
    for (; count > 0; --count) {
        char password[ERGOPW_MAX_LENGTH + 1];
        if (ergopw_model_generate(model, password, sizeof(password), length) < 0) {
            fprintf(stderr, _("ergopw: cannot generate a password: %s\n"), strerror(errno));
            status = 1;
            break;
        }
        if (puts(password) == EOF)
            break;
    }
    if (status == 0)
        status = output_status();
    ergopw_model_free(model);
    return status;
}
