# ergopw

Генератор паролей для Linux. Собирает псевдослова из английских триграмм, как [gpw](https://www.multicians.org/thvv/gpw-js.html), и учитывает удобство набора на US QWERTY по данным [Engram](https://doi.org/10.1080/10447318.2026.2665409).

```sh
autoreconf -fi && ./configure && make
make check
./ergopw --caps --comfort 0.75
```

По умолчанию пароль состоит из 22 букв. При такой длине минимальная энтропия — около 17,85 бита, с `--caps` — 66 бит. Параметры описаны в `./ergopw --help`.

`make docs` собирает документацию, `gear-hsh` — RPM для ALT Linux.
