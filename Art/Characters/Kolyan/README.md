# Колян-тракторист (клієнт)

Статус: модель, текстура, скелет, ваги, газовий ключ і дванадцять анімацій готові. Імпортовано в `/Game/Characters/Kolyan/`.
Підключено до `AYosypClient` (ключ `Client.Kolyan`). Автотести проходять.

Хто він (GDD, `Data/Clients.csv`): тракторист, високий бюджет, любить горілку з салом (гопак), запальний (лізе битися),
приходить увечері, потрібна репутація 40.

Пайплайн — як у діда Михайла (`Art/Characters/Mykhailo/README.md`). Силует робиться в Sculta, решта — у Blender:
UV, деталі в текстурі, скелет, ваги й анімації.

**Вигляд:** здоровань 185 см, пузо. Синій робочий комбінезон із плямами мастила поверх тільняшки, гумові чоботи, червона кепка
з козирком і значком-колесом. Неголений, червоний ніс, татуювання-якір на лівому передпліччі. У правій руці газовий ключ.

| Файл | Що це |
|---|---|
| `gen_kolyan.py` | генератор скриптів Sculta (python3, numpy, scipy); пише `Kolyan_parts.sculta`, `Kolyan.sculta`, `Kolyan_Wrench.sculta` |
| `Kolyan.sculta`, `SK_Kolyan.glb` | меш `SK_Kolyan` (WT=ok, 1.86 м); лямки комбінезону — окремі шматки |
| `Kolyan_parts.sculta`, `Kolyan_parts.glb` | той самий персонаж окремими частинами |
| `Kolyan_Wrench.sculta`, `SM_Kolyan_Wrench.glb`, `SM_Kolyan_Wrench_preview.png` | газовий ключ: півот у хваті, +Z уздовж ключа, губки на 44 см від хвату |
| `bake_rig_export_fbx.py` | Blender 5.x: UV, деталі в текстуру, атлас, 2 слоти матеріалу, скелет UE5, ваги, FBX |
| `anim_kolyan.py` | анімації ключами (викликається з `bake_rig_export_fbx.py`) |
| `T_Kolyan_BaseColor.png`, `SK_Kolyan.fbx` | атлас 1024×1024 і меш зі скелетом (слоти `M_Kolyan_Body`, `M_Kolyan_Face`) |
| `A_Kolyan_*.fbx` | анімації (лише скелет, на місці) |
| `SK_Kolyan_preview.png`, `SK_Kolyan_face_closeup.png`, `SK_Kolyan_anim_test.png` | рендери з текстурою й ключем у руці |

## Перебудова

```
python gen_kolyan.py
npx -y sculta-3d eval --strict --scene --out SK_Kolyan.glb < Kolyan.sculta
npx -y sculta-3d eval --strict --scene --out Kolyan_parts.glb < Kolyan_parts.sculta
npx -y sculta-3d eval --strict --scene --out SM_Kolyan_Wrench.glb < Kolyan_Wrench.sculta
& "C:\Program Files\Blender Foundation\Blender 5.3\blender.exe" -b --python bake_rig_export_fbx.py -- SK_Kolyan.glb T_Kolyan_BaseColor.png SK_Kolyan.fbx
```

Успішний прогін:
- `JOINTS inside mesh: 22 of 22`;
- `HEAT: … 0`;
- `STRAP weights from spine/clavicle` — лямки йдуть за хребтом і ключицями, а не за руками, тож не відриваються при піднятій руці;
- дванадцять рядків `ANIM …`;
- `RESULT OK`.

## Анімації
Усі 30 fps, на місці. Ключ у C++ продовжує передпліччя, тож у спокої він висить уздовж ноги.

| Анімація | Кадри | Коли грає (`AYosypClient`) |
|---|---|---|
| `A_Kolyan_Idle` | 110, цикл | важко дихає, переступає, роззирається, чухає потилицю лівою рукою |
| `A_Kolyan_Talk` | 72, цикл | торг: ліва рука пояснює долонею вгору, кивує |
| `A_Kolyan_Angry` | 48, цикл | лізе битися: ключ піднятий на Йосипа й трясеться, лівий кулак уперед |
| `A_Kolyan_Attack` | 30, раз | удар ключем згори |
| `A_Kolyan_Hit` | 36, раз | отримав удар: голова назад, руки розлетілися |
| `A_Kolyan_Hopak` | 150, цикл | горілка з салом (`Shared/hopak_anims.py`, k = 1.85/1.75): присядка з викиданням ніг, тупцювання з ключем над головою, розгін, стрибок-розніжка, приземлення |
| `A_Kolyan_RedEyes` | 180, раз (6 с) | хрінівка (`Shared/khrin_anims.py`): очі вискакують і пульсують (масштаб кісток `eye_l/eye_r`), б'є себе кулаком у груди; набирає повітря й на 4.6 с — «Апчхи!», кепка злітає |
| `A_Kolyan_Woozy/SitDown/Sit/LieDown/Sleep/GetUp` | — | «синька» від самогону, як у Михайла (`Shared/drunk_sleep_anims.py`) |
| `A_Kolyan_WallSitDown/WallSit/WallLieDown/WallSleep/WallGetUp` | — | «синька» на землі: Колян лавок не визнає (`RestSpot=Ground` у `Data/Clients.csv`) — сідає біля стіни, а без неї просто на землю |
| `A_Kolyan_Boil/FireBreath/PanicRun/Dunk/Walk` | — | перцівка, як у Михайла (`Shared/fire_anims.py`); кістка `cap` для кепки, слот `M_Kolyan_Hair` для вусів |

Очі (17.12.2026) — окремі білки з райдужкою й зіницею в текстурі (`gen_kolyan.py`: `face_eye`), кожне на своїй кістці `eye_l/eye_r` (розділ 5c `bake_rig_export_fbx.py`), як у Степана; вершини очей позначені червоним кольором вершин (5d) — за ним матеріал обличчя червонить усе око на `EyeRed`.

## У грі
- **Імпорт:** `scripts/import_kolyan_ue5.py` (редактор закритий — через `UnrealEditor-Cmd -run=pythonscript`, або Tools → Execute Python Script).
- **Підключення:** рядок `+Characters=(Key="Client.Kolyan",…)` у `Config/DefaultGame.ini`. Карту чіпати не треба: кожен `YosypClient` з `ClientId = Kolyan` стає Коляном.
- **Автотест:** `BetterCallYosyp.Orders.ClientCharacter` перевіряє, що Колян підхоплюється.
