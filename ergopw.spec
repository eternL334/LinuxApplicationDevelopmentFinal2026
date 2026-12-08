Name: ergopw
Version: 1.1
Release: alt1
Summary: Pronounceable password generator for US QWERTY keyboards
License: MIT and CC-BY-3.0
Group: Text tools
Url: https://github.com/eternL334/LinuxApplicationDevelopmentFinal2026
Source: %name-%version.tar
Requires: libergopw >= %version-%release

BuildRequires: gcc glibc-devel make autoconf automake libtool gettext-tools
BuildRequires: doxygen python3

%description
Generate lowercase English-like passwords using corpus frequencies,
Engram keyboard comfort scores and the Linux kernel random source.

%package -n libergopw
Summary: Shared library for generating pronounceable passwords
Group: System/Libraries

%description -n libergopw
The runtime library used by ergopw to generate passwords locally.

%package -n libergopw-devel
Summary: Header and linker files for libergopw
Group: Development/C
Requires: libergopw = %version-%release

%description -n libergopw-devel
Files needed to build C programs that call ergopw_generate().

%prep
%setup -q

%build
autoreconf -fi
%configure --disable-static --docdir=%_docdir/%name-%version
%make_build
%make_build docs

%install
%makeinstall_std
rm -f %buildroot%_libdir/libergopw.la
cp -a docs/html %buildroot%_docdir/%name-%version/

%check
make check

%files
%_bindir/ergopw
%_man1dir/ergopw.1*
%lang(ru) %_datadir/locale/ru/LC_MESSAGES/ergopw.mo
%doc %_docdir/%name-%version/README.md
%doc %_docdir/%name-%version/html

%files -n libergopw
%_libdir/libergopw.so.*
%dir %_docdir/%name-%version
%doc %_docdir/%name-%version/LICENSE
%doc %_docdir/%name-%version/data

%files -n libergopw-devel
%_includedir/ergopw.h
%_libdir/libergopw.so

%changelog
* Tue Dec 08 2026 eternl <dan_arist04@mail.ru> 1.1-alt1
- Make probability limits optional and typing comfort adjustable.

* Mon Dec 07 2026 eternl <dan_arist04@mail.ru> 1.0-alt1
- Initial release.
