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
    fputs(_("Usage: ergopw [--length N] [--count N]\n"
            "Generate English-like passwords for the US QWERTY keyboard.\n"
            "\n"
            "  -l, --length N   letters per password (8 to 128, default 22)\n"
            "  -n, --count N    number of passwords (default 1)\n"
            "  -h, --help       show this help and exit\n"), stdout);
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
    static const struct option options[] = {
        { "length", required_argument, NULL, 'l' },
        { "count",  required_argument, NULL, 'n' },
        { "help",   no_argument,       NULL, 'h' },
        { NULL,     0,                 NULL, 0 }
    };
    size_t length = ERGOPW_DEFAULT_LENGTH;
    uintmax_t count = 1;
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

    for (; count > 0; --count) {
        char password[ERGOPW_MAX_LENGTH + 1];
        if (ergopw_generate(password, sizeof(password), length) < 0) {
            fprintf(stderr, _("ergopw: cannot generate a password: %s\n"), strerror(errno));
            return 1;
        }
        if (puts(password) == EOF)
            return output_status();
    }
    return output_status();
}
