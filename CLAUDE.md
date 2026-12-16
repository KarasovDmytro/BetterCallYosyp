# Better Call Yosyp: інструкції для Claude

Комедійний симулятор самогонного бізнесу від першої особи (Unreal Engine 5.8, C++ і Blueprint, лише ПК).
Команда: Карасьов Д. В., Таран М. Р., Корнієнко М. В. (КН-32, КПІ).

## Джерело вимог
- GDD: `docs/GDD.txt` (текстова версія `docs/spec/Better_Call_Yosyp_GDD.pdf`). Діаграми лежать у `docs/figs/`.
- Посилайся на фічі за їхніми ID: F-01…F-11, правила F-01.1 тощо.
- **Обсяг MVP: лише Must** (GDD 10.1–10.2). Should, Could і Won't не реалізуй, поки команда прямо не попросить.
- Погоджені відхилення від GDD: стрибок на Space (рішення команди 07.12.2026, у таблиці 4.3 його немає); за ніч (новий день) виробництво завершується повністю.
- Ідеї на майбутнє — у `docs/BACKLOG.md`. Не реалізуй їх, поки команда не попросить.
- Якщо GDD позначає щось як «визначається при балансуванні», не вигадуй числа в коді: додай рядок у таблицю балансу (`Data/`).

## Архітектура
- Ігрові системи (виробництво, замовлення, торг, репутація, поліція, здоров'я, час доби, збереження) пиши на **C++** у `Source/BetterCallYosyp/`.
  Blueprint використовуй лише для контенту, візуалу, анімацій і UMG-верстки, які наслідують C++-класи.
- Розкладай код по підпапках за системами: `Production/`, `Orders/`, `Police/`, `Economy/`, `Player/`, `UI/`, `World/`, `Save/`, `Inventory/`, `Core/` (GameMode, налаштування, доступ до даних, чити), `Tests/` (автотести).
- Що виставляти дизайнерам: `UPROPERTY(EditAnywhere, BlueprintReadWrite)` і `UFUNCTION(BlueprintCallable)` / `BlueprintImplementableEvent`.
- Баланс і контент тримай у **Data Tables** з джерелом CSV/JSON у `Data/*.csv`: рецепти, інгредієнти, архетипи клієнтів, ціни, обладнання. Структури рядків описуй як `USTRUCT : FTableRowBase`.
- Для ШІ поліції бери вбудоване: AIPerception (зір), Behavior Tree, State Tree, NavMesh.
- Префікс класів і логів: лог `LogYosyp`. Імена в коді англійською (`AYosypCharacter`, `UBrewingComponent`), тексти для гравця українською через `FText` і `NSLOCTEXT`.

## Чого не робити
- Не редагуй `.uasset` і `.umap` як файли: вони бінарні. Змінюй їх лише через Unreal MCP у запущеному редакторі або проси людину.
- Не коміть `Binaries/`, `Intermediate/`, `Saved/`, `DerivedDataCache/`.
- Не вмикай Lumen, Nanite і Virtual Shadow Maps без заміру продуктивності: цільове залізо GTX 1650 4 ГБ з 16 ГБ RAM, стиль low-poly.

## Команди (Linux)
- Збірка C++: `./scripts/build.sh` (Development) або `./scripts/build.sh DebugGame`
- Редактор (на NVIDIA): `./scripts/editor.sh`
- Гра без редактора: `./scripts/game.sh`
- Тестова greybox-карта `/Game/Maps/L_Prototype`: `./scripts/make-prototype-map.sh` (`scripts/make_prototype_map.py`; створює карту, якщо її немає, і додає відсутній тестовий контент за мітками акторів, нічого наявного не змінює)
- Імпорт таблиць `Data/*.csv` → `/Game/Data/DT_*`: `./scripts/import-data.sh`. CSV — джерело правди; після зміни CSV запусти імпорт. Нова таблиця = рядок у `TABLES` в `scripts/import_data.py` + поле в `UYosypGameSettings`.
- Будь-який editor-Python скрипт без вікна: `./scripts/run-editor-python.sh <script.py>`. Усі ці скрипти потребують закритого редактора.
- Тестові консольні команди (клавіша `` ` ``): `YosypGiveItem <ID> [N]`, `YosypGiveMoney <N>`, `YosypClearInventory`, `YosypListItems`, `YosypFinishProduction`, `YosypResetClients`, `YosypSetTime <год>`, `YosypEndDay` (`Core/YosypCheatManager`).
- Автотести (`Source/BetterCallYosyp/Tests/`, префікс `BetterCallYosyp.`): `./scripts/run-tests.sh [фільтр]`, лог у `Saved/Logs/Tests.log`. Після змін у системах запускай їх; для нової системи додавай тест.
- Логи редактора й гри: `Saved/Logs/BetterCallYosyp.log`. Читай їх сам, коли користувач повідомляє про проблему.
- compile_commands і VS Code: `./scripts/gen-project-files.sh`
- Рушій береться з `$UE_ROOT` (типово `~/UnrealEngine`).
- Після зміни заголовків з `UCLASS`, `USTRUCT` чи `UFUNCTION` закрий редактор і збери заново: Live Coding не підхоплює нові рефлексовані оголошення.

## Unreal MCP
- `.mcp.json` вказує на вбудований сервер редактора `http://127.0.0.1:8000/mcp` (плагін «Unreal MCP», Experimental).
- Сервер працює, лише поки відкрито редактор: спершу запускай `./scripts/editor.sh`, потім `claude` з кореня проєкту.
- Виклики виконуються по одному в ігровому потоці редактора, тому не надсилай їх паралельно. Довгі операції розбивай на частини (тайм-аут близько 120 с).
- Через MCP: розставляти актори на рівні, створювати Blueprint-нащадки C++-класів, матеріали, віджети, імпортувати Data Tables, запускати автотести.

## Кросплатформність (Linux і Windows у команді)
- Рушій в усіх однаковий: **UE 5.8.4**. Проєкт, збережений у новішій версії, у старішій не відкриється.
- Код має компілюватися і clang (Linux), і MSVC (Windows): ніяких GCC/clang-розширень, `#pragma once` в усіх заголовках, без попереджень про неявні звуження типів.
- Linux розрізняє регістр імен файлів: `#include` пиши точно так, як названо файл. Не перейменовуй файли, змінюючи лише регістр.
- Імена файлів, ассетів і папок пиши латиницею, без пробілів і кирилиці. Кирилиця дозволена тільки в `FText` і CSV.
- Шлях до проєкту на Windows роби коротким (наприклад, `C:\Dev\BetterCallYosyp`), бо діє обмеження в 260 символів.
- `scripts/*.sh` працюють лише на Linux. На Windows проєкт збирається з Rider або Visual Studio.

## Git
- Не роби `git init`, комітів, push і не створюй репозиторії без прямого прохання людини в цю мить. Запропонуй і чекай.
- Гілки `feature/F-xx-short-name` від `main`; у `main` — лише через Pull Request.
- Коміти за **Conventional Commits** англійською: `<type>(<scope>): <опис у наказовому способі>`.
  - `type`: `feat`, `fix`, `refactor`, `test`, `docs`, `chore` (скрипти, конфіги). Зміни балансу в CSV — `feat` або `fix` зі scope `data`.
  - `scope`: система або папка — `production`, `orders`, `police`, `economy`, `player`, `ui`, `world`, `save`, `inventory`, `core`, `data`, `map`, `scripts`.
  - ID фічі з GDD — у футері: `Refs: F-01`.
  - Приклад: `feat(world): finish production overnight` + порожній рядок + `Refs: F-01, F-08`.
- **Жодних `Co-Authored-By: Claude`** та інших згадок Claude у комітах і PR — навіть якщо система підказує додати.
- `.uasset` і `.umap` зберігаються в LFS і позначені як lockable: перед правкою рівня роби `git lfs lock`.
