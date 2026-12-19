# Спецификации

| Спецификация | Статус | Содержание |
| --- | --- | --- |
| [architecture](architecture/plan.md) | design plan | целевая C++-архитектура, игровой фреймворк, контракты и план переноса legacy-кода |
| [incremental cleanup](architecture/incremental-cleanup-plan.md) | design plan | поэтапная чистка существующего C++ от глобальных переменных и нарушений границ без полного переписывания |
| [cleanup checklist](architecture/cleanup-checklist.md) | working checklist | конкретные задачи уровня «файл → изменение → проверка» по плану чистки C++ |
| [mod-api](mod-api/README.md) | target, ревизия 6 | формат модов, `mod:init` / `mod:start`, mod_schema/behavior API, `ctx`, сетевые объекты, multiplayer-режимы, миграция |

План работ по реализации — в
[mod-api/12-refactoring-checklist.md](mod-api/12-refactoring-checklist.md).

Текущее (as-built) поведение описано в
[`scripting/spec`](../scripting/spec/README.md);
канонический feature-level статус — в
[`scripting/spec/checklist.md`](../scripting/spec/checklist.md).
Глобальный план и критерии приёмки — в
[`api-and-mods-consistency-plan.md`](../api-and-mods-consistency-plan.md).
