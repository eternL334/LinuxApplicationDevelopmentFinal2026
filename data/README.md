# Источники модели ergopw

Четыре CSV-файла скопированы без изменений из проекта Арно Кляйна
`binarybottle/optimize_layouts`, коммит
`09165b2543d21c2dffe5dcdc047fb62cb3cf61e9`. Скрипт подготовки модели сверяет SHA-256
каждого файла с зафиксированной версией. [Исходный каталог Engram](https://github.com/binarybottle/optimize_layouts/tree/09165b2543d21c2dffe5dcdc047fb62cb3cf61e9/input)

| Файл | Поля, используемые ergopw |
|---|---|
| `english-letter-pair-counts-google-ngrams.csv` | `item_pair`, `score` — количество вхождений буквенной пары внутри английских слов |
| `english-letter-triple-counts-google-ngrams.csv` | `item_triple`, `score` — количество вхождений буквенной тройки |
| `engram_2key_scores.csv` | `position_pair`, `engram_avg4_score` — сводная оценка перехода между двумя позициями клавиш |
| `engram_3key_order_scores.csv` | `position_triple`, `engram_order` — оценка порядка движений пальцев при наборе трёх клавиш |

Автор таблиц Engram — Arno Klein. Репозиторий распространяется под
лицензией MIT. Уведомление правообладателя и условия сохранены в
отдельном файле. Работа описана в статье *Optimizing Comfortable Keyboard Layouts
Using Human Typing Preferences and Language-Dependent n-Grams: The Engram Study* (2026).
<a href="Engram-LICENSE">Лицензия Engram</a> · [Статья](https://doi.org/10.1080/10447318.2026.2665409) · [Архив исследования](https://osf.io/63cy8/)

Источником английских частот служит Google Books Ngram © Google, версия
`20120701`. Peter Norvig объединил регистры букв и подсчитал сочетания
внутри слов, встречавшихся не меньше 100 000 раз. Компиляция Google Books
предоставляется на условиях Creative Commons Attribution 3.0 Unported.
[Методика Норвига](https://www.norvig.com/mayzner.html) · [Исходный корпус и условия использования](https://storage.googleapis.com/books/ngrams/books/datasetsv3.html) · [CC BY 3.0](https://creativecommons.org/licenses/by/3.0/)

## Как воспроизвести модель

Из корня проекта запустите `python3 tools/build_model.py` для записи
`src/model.inc` или `python3 tools/build_model.py --check` для побайтовой
проверки. Достаточно стандартной библиотеки Python. Оба режима работают офлайн.

Скрипт оставляет латинские буквы и интерпретирует обозначения позиций по
US QWERTY. Для каждой стартовой пары и каждого допустимого продолжения он
сохраняет два целых коэффициента: базовый вес и вклад эргономики. При подготовке
модели библиотека объединяет их с выбранным значением `--comfort`, применяет
включённые ограничения и распределяет 65 536 равновероятных значений.
При округлении равных остатков приоритет
получает лексикографически меньшая пара или буква. [Формулы и границы вероятностей](../README.md)
