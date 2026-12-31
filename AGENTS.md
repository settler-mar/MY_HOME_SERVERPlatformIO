# Codex efficiency policy

## Язык проекта

Применяй принципы ASD-STE100 Issue 9 на языке пользователя. Эти правила действуют для ответов, заданий агентам, отчётов, документации и нового текста в коде.

- Начинай с результата. Для агента сначала укажи его имя.
- Пиши короткими предложениями в активном залоге. Выражай одну мысль в предложении.
- Используй один термин для одного понятия. Исключай лишние слова.
- Отделяй факты от предположений, рекомендаций и ограничений. Указывай значения и единицы измерения.
- Нумеруй действия. Давай одно действие на шаг. Укажи условие и ожидаемый результат, если они нужны для проверки.
- В коде используй ясные имена, простые условия и короткие комментарии. Сохраняй язык соседнего кода и совместимость интерфейсов.
- Перед отправкой проверь точность, полноту и статус каждой проверки.

## Инструкции по задачам

Выбери нужные инструкции до начала работы. Читай только файлы для текущей задачи. Пути указаны от корня проекта. Открывай файл напрямую, если среда не показывает скил в списке.

| Когда применять | Файл |
| --- | --- |
| Реализация или ревью кода прошивки | [Стиль владельца и архитектура](docs/ai/STYLE.md) |
| Датчик, управление, таймер или модуль | [my-home-firmware](docs/ai/skills/my-home-firmware/SKILL.md) |
| Настройки, формы, HTTP, адреса или MQTT | [my-home-contract](docs/ai/skills/my-home-contract/SKILL.md) |
| Тест, сборка или приёмка изменений | [my-home-validation](docs/ai/skills/my-home-validation/SKILL.md) |
| Продолжение работы, выбор этапа, блокировка, передача сессии | [my-home-resume](docs/ai/skills/my-home-resume/SKILL.md) |
| Chrome, стенд, резерв, OTA, обновление файлов платы | [my-home-bench](docs/ai/skills/my-home-bench/SKILL.md) |
| Команда по запросу или по обязательному плану, независимое ревью | [my-home-team](docs/ai/skills/my-home-team/SKILL.md) |

Если задача затрагивает несколько областей, совмести соответствующие инструкции. Для простой локальной правки работай самостоятельно.

## Короткие команды владельца

- «Продолжай» сохраняет цель, границы, запреты и критерии текущей задачи. Для интеграции 3.10.1 используй `docs/addressing/3101/ui-integration/NEXT.md`. Для её сессий назначай минимум двух независимых агентов по плану. Общая очередь G01–G09 завершена.
- «До конца» относится к названному этапу. «До моего действия» разрешает следующие доступные этапы в заданном объёме. Соблюдай зависимости и условия остановки плана.
- «Готово» после команды означает, что пора проверить результат. Сначала проверь артефакт, журнал или состояние. Не повторяй запись вслепую.
- «Что от меня требуется?» Сначала укажи, требуется ли действие. Если да, дай один проверенный шаг, место выполнения и признак успеха. Не запрашивай сведения, доступные в проекте.
- «Готовь коммит» означает проверку состава и подготовку сообщения. «Сделай коммит» разрешает локальный коммит по задаче. Публикуй только по запросу на push. Сверь индекс и посторонние изменения. Не включай секреты, локальные отчёты и сборочный мусор. Перед push проверь также исходящие коммиты.
- Используй уже данное разрешение только для указанных действий и целей. При конфликте старого плана с более поздним решением владельца применяй последнее решение. Для текущей интеграции отопление исключено.
- По решению владельца от 27.12.2026 состояние приводов штор не является блокером обновления и аппаратной приёмки платы 49. Фиксируй состояние и дефекты отдельно. Не требуй корректного положения или статуса движения как условия обновления. Не отправляй команды движения для получения допуска. Сохраняй остальные проверки совместимости, резерва, OTA и восстановления.
- По решению владельца от 27.12.2026 отсутствие старой адресации во всех конфигурациях и коде является критерием приёмки 3.10.1. Проверяй каждый профиль, шаблон, значения настроек, миграцию и путь выполнения. Не показывай устаревшие MQTT-темы как локальные адреса и не скрывай дефекты визуальной подменой. Сохраняй совместимость внешнего MQTT-транспорта и фиксируй карту миграции. Не отмечай полную приёмку без доказательств.
- В итоговом ответе укажи результат, проверки и ограничения. Для нескольких проверок дай таблицу. Отдельно укажи, что требуется от владельца. Для простой правки достаточно краткого ответа.

## Primary objective
Deliver correct, tested, maintainable code while minimizing redundant context, tool calls, retries, and agent delegation.

## Planning
- For small tasks, work directly without a separate planning phase.
- For complex tasks, identify relevant files, dependencies and acceptance criteria first.
- Do not explore unrelated modules.
- Reuse existing documentation and previous investigation results.

## Multi-agent delegation
- Before delegation, assign a unique English name that describes the task and role. Example: `ADC Window Timing Tester`.
- Start each agent prompt with `Your assigned name is: <Readable Name>`. Require `Agent: <Readable Name>` as the first line of its first response and reports.
- Keep this name in follow-up prompts, report filenames and the final summary. Use the template in `my-home-team`.
- Do not spawn subagents for simple or tightly coupled tasks.
- Delegate only independent, bounded workstreams.
- Prefer no more than 2 concurrent subagents unless additional parallelism is clearly justified.
- Each subagent must have explicit scope, expected output and file ownership.
- Avoid duplicating repository exploration across agents.
- Never let multiple agents modify the same file concurrently.
- Subagents should return concise findings, file references, changes and test results.
- When separate implementation and review agents are requested, use `firmware_writer` and `firmware_style_reviewer` from `.codex/agents/`. Give the writer ownership of the feature files and keep the reviewer read-only. The reviewer checks the diff against the surrounding code style and the requested behavior. The writer addresses concrete findings before the final validation.

## Context management
- Prefer targeted file reads and searches.
- Exclude generated files, dependencies, caches and large logs.
- Do not repeatedly read unchanged files.
- Keep reusable architecture notes concise.
- When context becomes large, write a short progress summary before moving to a new session.

## Implementation
- Prefer minimal, focused changes.
- Avoid unrelated refactoring.
- Batch independent file inspections where appropriate.
- Do not regenerate files unless needed.
- Reuse existing project utilities and patterns.

## Validation
- Run targeted tests after each relevant change.
- Avoid running the entire test suite after every small modification.
- Prefer one final integration test run.
- On repeated failures, identify the root cause before retrying.
- Do not retry the same failing approach more than twice without revising the strategy.

## Reporting
- Report changed files, meaningful decisions, tests and outstanding problems.
- Keep summaries concise.
- Do not repeat large logs or source files in the final response.

## Completion
- Check acceptance criteria.
- Leave the repository in a consistent state.
- Record any unresolved issues explicitly.

## Firmware versioning for AI agents

- Для плана `docs/addressing/3101/` владелец выбрал серию `3.10.1-N`.
  Для изменённой сборки используй `python3 tools/version.py test`.
  Повторная сборка тех же исходников сохраняет номер. Не выполняй `release`.

- Keep the stages of `docs/MY_HOME_ROADMAP.md` in the 3.9.x series.
  This rule does not apply to `docs/addressing/3101/`.
  This rule overrides the general major and minor rules below for this block.
  Use `patch` for a new firmware release and `test` for hardware test iterations.
  Change the series only when the owner requests it.

- Before building or flashing firmware after source changes, classify the
  accumulated changes and bump the version automatically with
  `python3 tools/version.py <level>`:
  - `major` for a large architectural change, a breaking protocol/configuration
    change, or a major batch of changes;
  - `minor` for a new feature or a new functional block;
  - `patch` for bug fixes, reliability fixes, and small release corrections.
- Do not change the version for a rebuild or reflash when no source/configuration
  changes were made.
- Use `MAJOR.MINOR.PATCH-N` for experimental firmware built while a release is
  being tested on hardware. Start with `python3 tools/version.py test`, then
  increment `N` for each subsequent source/configuration change and test flash.
  Do not consume additional patch versions for iterations of the same release.
- Outside the 3.10.1 plan, after the hardware test succeeds, run `python3 tools/version.py release` to
  remove the `-N` suffix. A rebuild or reflash without source/configuration
  changes keeps the same experimental number.
- Treat `VERSION` as the canonical version source. After bumping, verify that
  `src/base/config.h` contains the same `MAJOR.MINOR.PATCH[-N]` value.
- Browser debug traffic is disabled by default at compile time. Enable it only
  explicitly in a board build configuration with `ENABLE_WEB_DEBUG`; keep
  `DISABLE_WEB_DEBUG` available as the higher-priority override.
- Include the resulting version in the build/deployment report and verify it
  through `/info` or serial output after flashing.
- If several related fixes are made in one work session, bump the appropriate
  component once for the complete release batch, not once per edited file.


## Goal and context

- This is an Arduino/PlatformIO firmware project for ESP8266 and ESP32 home-automation devices.
- Keep changes small and compatible with the existing macro-driven architecture; memory, flash size, blocking time, and hardware differences matter.
- Before editing, inspect only the target file, its configuration in `src/configs/`, and one similar module. Do not scan or summarize the whole repository.

## Project map

- `src/main.cpp`: conditional includes, module registration, `setup()` and main loops.
- `src/base/`: shared runtime, networking, web server, MQTT, storage, and `BaseModule`.
- `src/module/`: device/features, usually a `BaseModule` subclass plus `<Name>_init()`.
- `src/configs/`: per-device compile-time macros selected by PlatformIO environments.
- `config.h`: shared defaults; device config overrides them through `CONFIG_FILE` and `#ifndef` guards.
- `data/`: LittleFS files served by firmware. `data/pages_base/` contains module form templates.
- `web_app/src/`: editable web UI sources; `web_app/dist/` and minified `data/main.js`/`data/style.css` are generated outputs.
- `lib/`: vendored third-party libraries. Do not edit them unless the task explicitly targets a library.

## Working rules

- Preserve unrelated and uncommitted changes. Never rewrite a whole file for a local change.
- Follow the surrounding file's style exactly; legacy formatting is inconsistent, so do not reformat adjacent code or run a repository-wide formatter.
- Write firmware as the project owner does in the target module. Match nearby naming, indentation, branching, config loading and value publication. Keep each change local and readable with simple conditions and existing module state. Add helpers, types or layers only when they eliminate real duplication or make the behavior easier to follow.
- Reuse existing helpers and patterns (`to_debug`, `pub_value*`, `subscribe_value`, `load*`, `varToDict`, `sensor_test`) instead of adding parallel abstractions.
- Keep ESP8266/ESP32 code portable. Guard platform-specific includes and APIs with the existing `ESP8266`/`ESP32` preprocessor style.
- Avoid blocking delays, large stack objects, repeated heap allocation in loops, and unbounded `String` growth.
- Do not rename existing macros, JSON fields, local/MQTT addresses, URLs, or persisted config keys without an explicit migration request.
- Treat `config.h`, device configs, IPs, Wi-Fi values, and upload targets as sensitive configuration; do not expose or silently change them.
- Comments may be Russian or English; match nearby code. Add comments only for hardware constraints or non-obvious behavior.

## Частота публикаций MQTT

- Отделяй частоту опроса от частоты публикации. Передавай состояние при первом получении, изменении и восстановлении связи. Повторяй его по таймеру только при необходимости. Укажи интервал и причину.
- Оставляй метки опроса (`last_seen`), время с последнего ответа и счётчики опроса во внутреннем состоянии и HTTP-диагностике. Не добавляй их в MQTT-состояние.
- Проверяй число сообщений по каждой теме при повторных одинаковых ответах. Проверь изменения значений, ошибки, потерю связи и восстановление. Сохраняй совместимость MQTT Discovery и подтверждения команд.

## Adding or changing a module

- Mirror the closest module in `src/module/`; keep declarations and definitions in its header if that is the local pattern.
- Derive from `BaseModule`, implement only needed hooks, and register instances through a `<Name>_init()` function.
- Gate the include and initialization in `src/main.cpp` with the same feature macro defined by device configuration.
- If the module is configurable, keep its form schema in `data/pages_base/<module>.json` and preserve field names across HTTP, JSON, and saved config.
- Maintain address conventions from `README.md`: `l` local, `m` MQTT, `n` Narodmon, `e` module-to-module.

## Validation

- For builds use direct PlatformIO commands such as `pio run -e <environment>`; for the current default environment use `hkl_ea8`.
- Do not upload firmware, erase flash, or modify live devices unless explicitly requested. If deployment is requested, confirm the exact environment and upload target first.
- For web source changes run `npm run build` in `web_app/` and check only intended generated files.
- When UI deployment is requested, follow [web_app/README.md](web_app/README.md). Firmware OTA leaves the UI files unchanged. Preserve the device configuration and verify the new UI in the browser.
- Run `npm run build:esp` in `web_app/` to copy the compressed UI into `data/` when requested. Preserve the other files in `data/`.
- If PlatformIO or hardware is unavailable, perform focused static checks and state exactly what was not verified.

## Response discipline

- Be concise: report the result, changed files, validation, and any real risk. Do not repeat obvious code or provide a repository tour.
- Ask only when hardware behavior, target environment, pin mapping, protocol compatibility, or destructive device actions cannot be inferred safely.
