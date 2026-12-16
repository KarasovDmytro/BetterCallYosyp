# Налаштування середовища (Linux Mint 22 / Ubuntu 24.04)

Перевірене залізо: i5-11300H, 16 ГБ RAM, GTX 1650 4 ГБ (PRIME on-demand) + Iris Xe.
Рушій і проєкт мають лежати на **ext4**, не на NTFS.

## 1. Системні пакети
    ./scripts/install-deps.sh

## 2. Unreal Engine 5.8 для Linux
1. Увійди в акаунт Epic Games і відкрий https://www.unrealengine.com/linux
2. Завантаж архів **Unreal Engine 5.8.x for Linux** (близько 30 ГБ, після розпакування близько 60 ГБ).
3. Розпакуй у `~/UnrealEngine`, щоб існував файл `~/UnrealEngine/Engine/Binaries/Linux/UnrealEditor`:

       mkdir -p ~/UnrealEngine && unzip ~/Downloads/Linux_Unreal_Engine_5.8*.zip -d ~/UnrealEngine

   Якщо всередині архіву є ще одна вкладена папка, перенеси її вміст на рівень вище.
   Інший шлях до рушія можна задати так: `export UE_ROOT=/шлях` (наприклад, у `~/.bashrc`).
4. Toolchain clang вже входить до складу бінарної збірки, окремо ставити clang не потрібно.

## 3. Перша збірка
    ./scripts/build.sh            # компілює модуль BetterCallYosyp
    ./scripts/editor.sh           # відкриває редактор на NVIDIA

Перший запуск триватиме довго: компілюються шейдери (DDC). Це нормально, вікно може «висіти» 20–40 хвилин.

## 4. IDE
- **Rider** (безкоштовний для некомерційного використання, найкраща підтримка UE) **або**
- **VS Code** + розширення *clangd* і *C#*: `./scripts/gen-project-files.sh`, потім відкрий `BetterCallYosyp.code-workspace`.

## 5. Підключення Claude до редактора (Unreal MCP)
1. У редакторі: Edit → Plugins → знайди **Unreal MCP**, переконайся, що він увімкнений; знайди **All Toolsets** і теж увімкни. Перезапусти редактор.
2. Edit → Editor Preferences → Agentic Workflows → Model Context Protocol: має стояти галочка **Auto Start Server** (порт 8000).
3. За потреби натисни *Generate Client Config* (Claude Code), щоб оновити `.mcp.json`. У репозиторії він уже лежить.
4. Запускай `claude` з кореня проєкту при відкритому редакторі. На запит Claude Code схвали сервер `unreal-mcp`.

## 5a. Генерація 3D-моделей (Sculta)
Моделі для гри генеруємо через Claude і [Sculta](https://github.com/wrong-nebula/sculta). Інструкція для Claude вже лежить у репозиторії: `.claude/skills/sculta/SKILL.md`.
Сам інструмент кожен підключає собі один раз (на рівні користувача, не проєкту — щоб у кожного міг бути свій варіант):

- **Простий варіант, Linux і Windows** — потрібен [Node.js LTS](https://nodejs.org):

      claude mcp add --scope user sculta -- npx -y -p sculta-3d sculta-mcp

- **Швидший нативний варіант** — встанови бінарники `sculta` і `sculta-mcp` за інструкцією з репозиторію Sculta, потім:

      claude mcp add --scope user sculta -- ~/.local/bin/sculta-mcp

Перезапусти `claude` і перевір `/mcp`: сервер `sculta` має бути connected. Куди класти моделі — див. розділ «Спільна робота з файлами» в `CLAUDE.md`.

## 6. Git LFS / GitHub
Один раз на комп'ютер:

    git lfs install

Безкоштовна квота LFS на GitHub — 1 ГБ сховища і 1 ГБ трафіку на місяць. Стеж за розміром `Content/`.

### Як отримати проєкт (колегам)

    git clone https://github.com/<власник>/BetterCallYosyp.git
    cd BetterCallYosyp
    ./scripts/build.sh && ./scripts/editor.sh      # Linux; Windows — див. нижче

У репозиторії немає `Binaries/`, `Intermediate/`, `Saved/`, `DerivedDataCache/`: кожен збирає C++ у себе.
Карта і Data Tables лежать у `Content/` (через LFS), тож перегенеровувати їх не треба.

### Щоденна робота
1. `git switch main && git pull` — забери свіже.
2. `git switch -c feature/F-03-orders` — своя гілка під задачу.
3. Перед правкою `.umap` або спільного `.uasset`: `git lfs lock <файл>`. Бінарні файли не зливаються, тож двоє не правлять одну карту одночасно.
4. Коміти — **Conventional Commits** англійською, ID фічі у футері:

       feat(production): add drink quality to still output

       Refs: F-02

   Типи: `feat`, `fix`, `refactor`, `test`, `docs`, `chore`. Без `Co-Authored-By` від ШІ.
5. `git push -u origin feature/F-03-orders`, відкрий Pull Request у `main`, хай хтось із команди гляне й змерджить.
6. Після мерджу: `git lfs unlock <файл>`.

## Для колег на Windows
1. Встанови **Epic Games Launcher** → Unreal Engine → **5.8.4** (саме цю версію, не 5.9 preview).
2. Встанови **Visual Studio 2022** з наборами *Game development with C++* і *Desktop development with C++*. Може знадобитися MSVC і Windows SDK тієї версії, яку вимагають release notes 5.8. Rider встановлюється замість VS-IDE, але компілятор MSVC однаково потрібен.
3. Встанови **Git for Windows**, потім виконай `git lfs install`.
4. Клонуй проєкт у короткий шлях, наприклад `C:\Dev\BetterCallYosyp`.
5. Правий клік на `BetterCallYosyp.uproject` → *Generate Visual Studio project files*. Потім відкрий проєкт у Rider або VS і збери конфігурацію *Development Editor*. Інший варіант: просто двічі клікни `.uproject` і погодься на компіляцію.
6. Перед тим як правити рівень (`.umap`) чи спільний ассет, виконай `git lfs lock <файл>`, а після коміту — `git lfs unlock <файл>`.

## Відомі нюанси Linux
- Ноутбук з двома GPU: `scripts/editor.sh` виставляє змінні PRIME offload, інакше UE стартує на Iris Xe.
- Якщо редактор падає на старті з помилкою Vulkan, перевір `vulkaninfo --summary | grep deviceName`: у списку має бути GTX 1650.
- Не відкривай проєкт із NTFS-диска (`/mnt/Disk1`).
