# Дільничний Саня (пілот №1), v4

Статус: модель, текстура, скелет і ваги готові. FBX чекає ручного імпорту в UE5 і перевірки поруч із SK_Mannequin.

| Файл | Що це |
|---|---|
| `gen_sanya.py` | генератор скриптів Sculta (python3, numpy, scipy); параметри форми зверху файлу. Пише `Sanya_parts.sculta` і `Sanya.sculta` поруч із собою |
| `Sanya.sculta` | злитий меш `SK_Sanya`: WT=ok, NM=0, 1.80 м, UV-атлас, smooth за кутом 50° |
| `Sanya_parts.sculta`, `Sanya_parts.glb` | той самий персонаж окремими частинами (для колекцій у .blend) |
| `SK_Sanya.glb` | експорт Sculta (вхід для Blender) |
| `Sanya_Baton.sculta`, `SM_Sanya_Baton.glb` | дубинка, pivot у хваті |
| `T_Sanya_Decal_Police.png` | джерело напису ПОЛІЦІЯ (білий на прозорому, шрифт Fira Sans ExtraBold, OFL); у гру окремо не йде |
| `bake_rig_export_fbx.py` | Blender 5.x: деталі в текстуру, запікання атласу, 2 слоти матеріалу, скелет UE5 (23 кістки), ваги, FBX |
| `T_Sanya_BaseColor.png` | запечений атлас 1024×1024 |
| `SK_Sanya.fbx` | меш + скелет для імпорту в UE5 (9 796 трикутників, слоти `M_Sanya_Body`, `M_Sanya_Face`) |
| `SK_Sanya_preview.png`, `SK_Sanya_face_closeup.png`, `SK_Sanya_pose_test.png` | рендер FBX із текстурою (Cycles) і тест деформації |

Матеріали face* (обличчя, ніс, окуляри, брови) йдуть у слот `M_Sanya_Face`, решта в `M_Sanya_Body`.

## Перебудова

```
python gen_sanya.py
npx -y sculta-3d eval --strict --scene --out SK_Sanya.glb < Sanya.sculta
npx -y sculta-3d eval --strict --scene --out Sanya_parts.glb < Sanya_parts.sculta
& "C:\Program Files\Blender Foundation\Blender 5.3\blender.exe" -b --python bake_rig_export_fbx.py -- SK_Sanya.glb T_Sanya_BaseColor.png SK_Sanya.fbx
```

Наприкінці вивід Blender має містити `JOINTS inside mesh: 22 of 22`, `HEAT: вершин без ваг після Bone Heat: 0` і `RESULT OK`.

## Що змінено у v4
- Козирок: напівовал, що виходить з-під околиша й нахилений донизу (раніше стирчав окремою пластиною).
- Плечі: торс і жилет звужені вгорі, жилет сидить як безрукавка з проймою, без сходинки над рукавом.
- Окуляри: краплеподібні авіатори в золотистій оправі з подвійним містком, лінзи не заходять в обличчя.
- Текстура: світловідбивні смуги, ПОЛІЦІЯ на спині й грудях, темний околиш і золота кокарда (проєкція в шейдері, запікається в атлас).
- Ваги: Bone Heat не працював на масштабі 1.8 м, і всі вершини діставали запасні ваги за відстанню. Тепер ваги рахуються на тимчасовій копії, збільшеній у 10 разів.
- `gen_sanya.py` більше не пише `sanya.sculta` (на Windows цей файл перезаписав би `Sanya.sculta`).

## У грі
Імпорт: `scripts/import_sanya_ue5.py` у відкритому редакторі (Tools → Execute Python Script) створює `/Game/Characters/Sanya/` (SK_Sanya, T_Sanya_BaseColor, M_Sanya_Body, M_Sanya_Face, SM_Sanya_Baton, A_Sanya_Idle/Walk/Run/Attack/Stunned/Suspicious). Патрульний `AYosypPolice` бере Саню, дубинку й анімації з Yosyp Art → Characters (ключ `Police`, рядок `+Characters=…` у `Config/DefaultGame.ini`), тож усі патрульні на будь-якій карті стають Санями без змін карти.

## Анімації
`anim_sanya.py` (викликається з `bake_rig_export_fbx.py`) генерує ключами 6 анімацій на місці, 30 fps, кожну окремим FBX без меша:

| Анімація | Кадри | Коли грає |
|---|---|---|
| `A_Sanya_Idle` | 72, цикл | стоїть (дихає, оглядається) |
| `A_Sanya_Walk` | 24, цикл, під 153 см/с | патруль (play rate = швидкість / 153) |
| `A_Sanya_Run` | 18, цикл, під 338 см/с | погоня за класичною схемою бігу: корпус уперед, широкий крок із повним відштовхом, лікті відведені від тіла, великий мах рук (кулак до підборіддя, лікоть за спину) з легким запізненням, плечі назустріч тазу (play rate = швидкість / 338) |
| `A_Sanya_Attack` | 21, раз | удар дубинкою (замах з-за голови) |
| `A_Sanya_Stunned` | 48, цикл | оглушений (хитається) |
| `A_Sanya_Suspicious` | 90, цикл | придивляється вдалину: ліва долоня козирком під кашкетом, над окулярами (у правій дубинка); голова, плечі й рука повільно оглядають місцевість |
| `A_Sanya_Hit` | 24, раз | отримав удар від Йосипа, ще не оглушений: голова назад, руки в боки, півкроку назад (поле `HitAnim`) |

Перевірка: `SK_Sanya_anim_test.png` — рендер ключових кадрів із експортованих FBX. Швидкості циклів рахуються з довжини ноги й розмаху стегна (`cycle_speed`) і вписані в `WalkAnimSpeed`/`RunAnimSpeed` у `Config/DefaultGame.ini`; якщо змінюєш цикл, онови й їх.

## Осі й масштаб для UE5
Об'єкт скелета називається `Armature`, тож UE не додає зайвої кістки над `root`. Експорт іде з `FBX_SCALE_ALL`: сантиметри запікаються в меш і кістки, масштаб вузлів 1, зріст в UE5 180 см.
У Blender персонаж дивиться в −Y, ліва сторона (`_l`) = +X. Після імпорту FBX в UE5 скелетний меш має дивитися в +Y, як SK_Mannequin. У Character Blueprint меш повертають на −90° по Yaw, щоб персонаж дивився вперед (+X).
