AC_PREREQ([2.69])
AC_INIT([ergopw], [1.0], [https://github.com/eternL334/LinuxApplicationDevelopmentFinal2026/issues])
AC_CONFIG_SRCDIR([src/ergopw.c])
AC_CONFIG_AUX_DIR([build-aux])
AC_CONFIG_MACRO_DIR([m4])
AM_INIT_AUTOMAKE([foreign subdir-objects])
AC_CONFIG_HEADERS([config.h])
AC_PROG_CC
LT_INIT([disable-static])
AC_CHECK_FUNCS([getrandom], [], [AC_MSG_ERROR([Linux getrandom() is required])])
AM_GNU_GETTEXT_VERSION([0.19.8])
AM_GNU_GETTEXT([external])
AC_CONFIG_FILES([Makefile po/Makefile.in Doxyfile])
AC_OUTPUT
