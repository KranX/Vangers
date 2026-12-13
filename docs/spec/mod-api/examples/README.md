# Примеры

Примеры нормативны: они показывают целевой API, а не текущую
реализацию. Когда пример вынесен в `mods/<name>`, его можно проверить
командой:

```text
vangers mod validate mods/<name>
vangers mod schema mods/<name>
```

| Пример | Что показывает |
| --- | --- |
| [turret.md](turret.md) | side-мод: тип объекта, view, `on_tick`, публичный `deploy` |
| [control-point.md](control-point.md) | Lua-режим: типы marker/result, settings, host |
| [checkpoint-race.md](checkpoint-race.md) | встроенный драйвер и слоты |
| [content-only.md](content-only.md) | мод без Lua |

Все примеры используют schema 2 и `api = 2`.
