# Пример: content-only мод

Мод добавляет предметы и не содержит Lua. Ему не нужны сетевые
объекты, режимы или поведение.

## Манифест

```toml
schema = 2
name = "extra_items"
version = "1.0.0"
api = 2
requires = ["content"]
dependencies = []
```

`requires = ["content"]` обязателен: без него `content/` запрещён.

## Пакет

```text
mods/extra_items/
├─ mod.toml
├─ README.md
└─ content/
   └─ items.toml
```

`main.lua` нет. Загрузчик видит `content/`, проверяет capability и
загружает `content/**/*.toml` по относительному пути.

## `content/items.toml`

```toml
[[items]]
name = "EXTRA_REPAIR"
type = 501
size = 1
count = 1

[[items]]
name = "EXTRA_FUEL"
type = 502
size = 1
count = 5
```

Формат content-пака не меняется этой спецификацией; здесь показан
минимальный item-пример. Полный список секций и полей — в
[`scripting/data.md`](../../../scripting/data.md).

## Что происходит при загрузке

1. `mod.toml` парсится, `requires` проверяется.
2. `main.lua` нет — мод считается content-only.
3. `content/` обходится, TOML-файлы валидируются.
4. `package_hash` считается по всем файлам, включая `README.md`.
5. `mod_schema` пуст: объектов и режимов нет.
6. `behavior` пуст: `mod:start` нет.
7. Мод попадает в manifest и в content registry.

## Чего здесь нет

- `content/types.toml` — объекты объявляются только в `mod:init`;
- `content/modes.toml` — режимы объявляются только в `mod:init`;
- `capabilities` — заменён на `requires`;
- `entry` — заменён на `main.lua`;
- `trusted` — это политика сервера, не поле мода.

## Проверка

```text
vangers mod validate mods/extra_items
vangers mod hash mods/extra_items
```

`mod_schema` для такого мода пуст:

```toml
schema = 2
name = "extra_items"
version = "1.0.0"
api = 2
requires = ["content"]
dependencies = []
```

## Когда всё-таки нужен `main.lua`

Если мод добавляет объект, режим или поведение — нужен `main.lua` с
`mod:init` и/или `mod:start`. Content-only — это только данные.
