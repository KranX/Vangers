# Приложение B. Лимиты и ошибки

## B.1. Лимиты пакета

| Лимит | Значение |
| --- | --- |
| включённых модов | 128 |
| файлов в одном моде | 1024 |
| размер одного файла | 16 MiB |
| суммарный размер мода | 64 MiB |
| длина relative path | 240 байт |
| длина имени мода | 32 символа |
| длина имени объекта/режима | 96 байт |
| длина свойства/слота/настройки | 32 байта |

Превышение — structural error: мод не загружается.

## B.2. Лимиты `mod_schema`

| Лимит | Значение |
| --- | --- |
| объектов на мод | 64 |
| свойств на объект | 32 |
| режимов на мод | 16 |
| слотов на режим | 32 |
| access-правил на режим | 32 |
| настроек на режим | 32 |
| версия объекта/режима | `1..65535` |
| `max_text` | `1..256` |
| `slot` | 32 байта |

## B.3. Лимиты runtime

| Лимит | Значение |
| --- | --- |
| create-очередь | 32 |
| update-очередь | 32 |
| delete-очередь | 32 |
| событий объектов на тик | 256 |
| `find` результатов | 1024 |
| активных объектов мода | 1024 |
| таймеров мода | 128 |
| подписок мода | 256 |
| RNG-потоков мода | 64 |
| save-ключей мода | 1024 |
| длина `ctx.log` | 1024 байта |
| длина `view.model` | 64 байта |
| длина `view.label` | 64 байта |
| `x`, `y` | `-1000000..1000000` |
| `radius` | `0..32767` |
| `team` | `0..31` |

Лимиты сервера могут быть меньше; клиент обязан обрабатывать
`limit_exceeded` как runtime-ошибку.

## B.4. Бюджет выполнения

| Фаза | VM instructions на вызов |
| --- | --- |
| `mod:init` | 2 000 000 |
| `mod:start` | 2 000 000 |
| callback объекта | 200 000 |
| `multiplayer_mode:on_tick` | 1 000 000 |
| `multiplayer_mode:on_start` / `on_finish` | 500 000 |
| публичная функция мода | 1 000 000 |

Превышение — `script_budget`. Для `mod:init` / `mod:start` это
mod_schema/behavior error; для callback — ошибка callback'а.

Хост МОЖЕТ добавить wall-clock budget (например, 50 ms на callback),
но VM budget обязателен и детерминирован.

## B.5. Форма ошибки

```lua
{
	code = "property_out_of_range",
	message = "angle must be in 0..4095",
	property = "angle",
	object_id = 42,
	creation_id = 7,
	path = "mods/turret/main.lua",
	line = 12,
}
```

| Поле | Обязательно | Значение |
| --- | --- | --- |
| `code` | да | стабильный snake_case |
| `message` | да | человекочитаемое объяснение |
| `property` | нет | имя свойства |
| `object_id` | нет | id объекта |
| `creation_id` | нет | id создания |
| `path` | нет | путь к файлу |
| `line` | нет | строка |

`code` — стабильный код; `message` — для человека.

## B.6. Ошибки манифеста

| Код | Причина |
| --- | --- |
| `manifest_parse` | TOML не парсится |
| `manifest_unknown_key` | неизвестный ключ |
| `manifest_missing_key` | нет обязательного ключа |
| `manifest_bad_name` | имя не по грамматике |
| `manifest_reserved_name` | имя — ключевое слово Lua |
| `manifest_duplicate_name` | два мода с одним `name` |
| `manifest_bad_version` | версия не semver |
| `manifest_bad_api` | `api` не 1/2 |
| `manifest_bad_schema` | `schema` не 1/2 |
| `manifest_schema_api_mismatch` | schema 1 + api 2 или schema 2 + api 1 |
| `manifest_unknown_capability` | неизвестный `requires` |
| `manifest_core_capability` | core-capability в `requires` |
| `manifest_duplicate_capability` | дубликат capability |
| `manifest_bad_dependency` | неверная строка зависимости |
| `manifest_duplicate_dependency` | дубликат зависимости |
| `manifest_self_dependency` | мод зависит от себя |
| `manifest_dependency_missing` | зависимости нет |
| `manifest_version_conflict` | версия не подходит |
| `manifest_dependency_cycle` | цикл |
| `manifest_dependency_failed` | зависимость не загрузилась |
| `manifest_missing` | каталог без `mod.toml` в strict-режиме |
| `manifest_empty_mod` | нет `main.lua` и `content/` |
| `manifest_content_capability` | `content/` без capability |
| `manifest_legacy_mod_schema_file` | `types.toml` / `modes.toml` в schema 2 |
| `manifest_legacy_mod_schema_section` | `[[objects]]` / `[[game_modes]]` в content TOML |
| `manifest_bad_module` | `main.lua` вернул не таблицу |

## B.7. Ошибки `mod_schema`

| Код | Причина |
| --- | --- |
| `mod_schema_bad_schema` | schema не равна 2 |
| `mod_schema_bad_api` | api не равна 2 |
| `mod_schema_bad_mod_name` | имя мода не по грамматике |
| `mod_schema_bad_mod_version` | версия мода не semver |
| `mod_schema_limit_exceeded` | превышен лимит объектов/свойств/режимов/слотов/access/settings |
| `mod_schema_duplicate_object_type` | два типа объекта с одним именем |
| `mod_schema_bad_object_type_name` | имя типа объекта не по грамматике |
| `mod_schema_bad_version` | версия вне 1..65535 |
| `mod_schema_missing_visible_to` | тип объекта без `visible_to` |
| `mod_schema_bad_visible_to` | неизвестное `visible_to` |
| `mod_schema_bad_team` | `team` без `visible_to = "team"` |
| `mod_schema_duplicate_property` | два свойства с одним именем |
| `mod_schema_bad_property` | неизвестный ключ или тип свойства |
| `mod_schema_bad_range` | min > max или нет границы у не-opaque int |
| `mod_schema_reserved_property` | зарезервированное имя свойства |
| `mod_schema_duplicate_multiplayer_mode` | два режима с одним именем |
| `mod_schema_bad_multiplayer_mode_name` | имя режима не по грамматике |
| `mod_schema_unknown_object_type` | слот ссылается на неизвестный тип |
| `mod_schema_bad_object_type_slot` | имя слота не по грамматике |
| `mod_schema_duplicate_object_type_slot` | два слота с одним именем |
| `mod_schema_unknown_slot` | `access` на неизвестный слот |
| `mod_schema_bad_access` | значение вне `owner/host/everyone` |
| `mod_schema_duplicate_access` | две записи для одного слота |
| `mod_schema_bad_setting` | неверный тип/ключ настройки |
| `mod_schema_duplicate_setting` | две настройки с одним именем |
| `mod_schema_reserved_setting` | зарезервированное имя настройки |
| `mod_schema_ext_objects_disabled` | непустой `mod_schema` при `--ext-types=off` |
| `mod_schema_frozen` | изменение после `mod:init` |

## B.8. Ошибки поведения

| Код | Причина |
| --- | --- |
| `behavior_unknown_object_type` | регистрация необъявленного типа объекта |
| `behavior_unknown_multiplayer_mode` | регистрация необъявленного режима |
| `behavior_duplicate_registration` | повторная регистрация |
| `behavior_unregistered_multiplayer_mode` | режим объявлен, но не зарегистрирован |
| `behavior_outside_start` | регистрация вне `mod:start` |
| `behavior_duplicate_callback` | два callback на событие |
| `behavior_bad_setting_default` | default вне диапазона/типа |
| `behavior_unknown_setting` | default для необъявленной настройки |
| `behavior_missing_setting_default` | у настройки нет default |
| `behavior_duplicate_setting_default` | два default на одну настройку |
| `behavior_driver_conflict` | два драйвера или драйвер + on_tick |
| `behavior_missing_slot` | драйверу не хватает слота |
| `behavior_missing_setting` | драйверу не хватает настройки |
| `behavior_missing_setter` | не вызван обязательный сеттер |
| `behavior_bad_setter` | значение сеттера вне диапазона |

## B.9. Ошибки контекста

| Код | Причина |
| --- | --- |
| `ctx_read_only` | запись в `ctx` |
| `ctx_unknown_namespace` | неизвестное поле `ctx` |
| `requires_missing` | известное, но не разрешённое поле |
| `not_connected` | сеть недоступна |
| `not_available` | пространство недоступно на хосте |
| `invalid_argument` | неверный тип аргумента |
| `limit_exceeded` | превышен лимит |

## B.10. Ошибки объектов

| Код | Причина |
| --- | --- |
| `unknown_object_type` | тип не в registry |
| `unknown_property` | свойство не объявлено |
| `missing_property` | нет required-свойства |
| `property_out_of_range` | int вне диапазона |
| `property_text_too_long` | text длиннее max_text |
| `invalid_filter` | неизвестный ключ фильтра |
| `not_authorized` | нет прав |
| `object_not_found` | id не найден |
| `stale_revision` | ревизия устарела |
| `queue_full` | очередь заполнена |
| `server_rejected` | сервер отклонил |

## B.11. Ошибки multiplayer-режима

| Код | Причина |
| --- | --- |
| `multiplayer_mode_not_active` | `finish`/`setting` вне режима |
| `multiplayer_mode_already_finished` | повторный `finish` |
| `multiplayer_mode_bad_reason` | reason не по грамматике |
| `multiplayer_mode_bad_setting` | настройка вне диапазона |
| `multiplayer_mode_script_error` | ошибка в `on_tick` |

## B.12. Сетевые ошибки

| Код | Где | Действие |
| --- | --- | --- |
| `manifest_mismatch` | сервер | join rejected |
| `mod_schema_mismatch` | сервер | join rejected |
| `behavior_mismatch` | клиент | join rejected |
| `capability_missing` | клиент/сервер | refuse connection |
| `property_violation` | сервер | object_rejected |
| `object_rejected` | сервер | событие `rejected` |
| `host_changed` | сервер | `on_host_start` |

## B.13. Ошибки инструментов

| Код | Причина |
| --- | --- |
| `usage` | неверные аргументы CLI |
| `io_error` | файл не читается |
| `dump_error` | `mod_schema` не сериализуется |
| `hash_error` | пакет не хешируется |

## B.14. Политика обработки

| Класс | Пример | Поведение |
| --- | --- | --- |
| Structural | bad `mod.toml` | набор не загружается |
| ModSchema | bad `mod:init` | мод disabled; join rejected |
| Behavior | bad `mod:start` | мод unload; клиент отключается |
| Callback | ошибка в `on_tick` | callback disabled; лог |
| Runtime | `not_authorized` | `false, error` / `rejected` |
| Network | hash mismatch | join rejected |
| Tooling | bad path | exit code 1 |

Ошибка автора (неверный тип аргумента, неизвестное имя) бросается как
Lua error. Ожидаемая runtime-ситуация возвращается как `false, error`.
