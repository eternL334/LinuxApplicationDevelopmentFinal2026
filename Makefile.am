ACLOCAL_AMFLAGS = -I m4
SUBDIRS = po
AM_CPPFLAGS = -I$(top_srcdir)/include

lib_LTLIBRARIES = libergopw.la
libergopw_la_SOURCES = src/ergopw.c src/model.inc
libergopw_la_LDFLAGS = -version-info 1:0:1 -no-undefined
include_HEADERS = include/ergopw.h
noinst_HEADERS = src/ergopw-internal.h

bin_PROGRAMS = ergopw
ergopw_SOURCES = src/main.c
ergopw_CPPFLAGS = $(AM_CPPFLAGS) -DLOCALEDIR='"$(localedir)"'
ergopw_LDADD = libergopw.la $(LIBINTL)

check_PROGRAMS = test_ergopw
test_ergopw_SOURCES = tests/test_ergopw.c
test_ergopw_LDADD = libergopw.la
test_ergopw_LDFLAGS = -export-dynamic
TESTS = test_ergopw tests/test_cli.sh

PYTHON3 = python3
check-local: test_ergopw$(EXEEXT)
	$(PYTHON3) -B -m unittest discover -s "$(srcdir)/tests" -p test_model.py
	$(PYTHON3) -B "$(srcdir)/tests/test_profiles.py" ./test_ergopw$(EXEEXT) --dump-profiles
	$(MSGFMT) --check --output-file=/dev/null "$(srcdir)/po/ru.po"

dist_man_MANS = man/ergopw.1
dist_doc_DATA = README.md LICENSE
modeldocdir = $(docdir)/data
dist_modeldoc_DATA = data/README.md data/Engram-LICENSE

DOXYGEN = doxygen
.PHONY: docs
docs:
	$(DOXYGEN) Doxyfile

clean-local:
	rm -rf docs/html

EXTRA_DIST = tests/test_cli.sh tests/test_model.py tests/test_profiles.py tools/build_model.py \
	data/english-letter-pair-counts-google-ngrams.csv \
	data/english-letter-triple-counts-google-ngrams.csv \
	data/engram_2key_scores.csv data/engram_3key_order_scores.csv \
	ergopw.spec .gear/rules
