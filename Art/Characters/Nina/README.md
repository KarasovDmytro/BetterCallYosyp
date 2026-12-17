# Тітка Ніна, сусідка-пенсіонерка (клієнт)

Статус: модель, текстура, скелет, ваги, авоська й анімації готові. Імпортовано в `/Game/Characters/Nina/`.
Підключено до `AYosypClient` (ключ `Client.Nina`). Автотести проходять.

Хто вона (GDD, `Data/Clients.csv`): сусідка-пенсіонерка, низький бюджет, любить хрінівку, спокійна, приходить удень.
Після самогону відпочиває на лавці (`RestSpot=Bench`).

Пайплайн — як у Степана (`Art/Characters/Stepan/README.md`). Поділ халата має м'які ваги, як спідниця Параски
(`Art/Characters/Paraska/README.md`).

**Вигляд:** пухкенька міська пенсіонерка, 160 см.
- Синій халат у рожеві квіточки до колін:
  - пишні короткі рукави;
  - планка з ґудзиками;
  - накладні кишені;
  - білий мереживний комірець і облямівка подолу.
- Під халатом гірчична в'язана кофта: її рукави з манжетами видно до зап'ясть.
- Кучерява фіолетова хімзавивка.
- Обличчя:
  - круглі окуляри на ланцюжку;
  - підведені брови;
  - блакитні тіні, рум'янець, червона помада;
  - родимка біля губ.
- Товсті колготи, бордові капці з хутром.
- У правій руці помаранчева авоська з трилітровою банкою огірків.

Окремі шматки меша:
- **Очі:** білки з сіро-блакитними зіницями, кожне око на своїй кістці (`eye_l`, `eye_r`, дочірні `head`).
- **Зачіска:** сидить на кістці `cap`, як кашкет у чоловіків. У перцівці вона злітає, як кришка самовара, а під нею
  намальоване коротке волосся.
- **Окуляри з ланцюжком:** окремі, бо злиття різало б обличчя.

| Файл | Що це |
|---|---|
| `gen_nina.py` | генератор скриптів Sculta (python3, numpy, scipy); пише `Nina_parts.sculta`, `Nina.sculta`, `Nina_Avoska.sculta` |
| `Nina.sculta`, `SK_Nina.glb` | меш `SK_Nina` (1.61 м) і окремі шматки: зачіска `perm`, білки очей, окуляри, ланцюжок |
| `Nina_parts.sculta`, `Nina_parts.glb` | той самий персонаж окремими частинами |
| `Nina_Avoska.sculta`, `SM_Nina_Avoska.glb` | авоська з банкою: півот у хваті, +Z уздовж передпліччя (звисає з кулака), низ на 36 см від хвату |
| `bake_rig_export_fbx.py` | Blender 5.x: UV, деталі в текстуру, атлас, 3 слоти матеріалу, скелет UE5, ваги (м'який поділ), кістки `cap`, `eye_l`, `eye_r`, FBX |
| `anim_nina.py` | анімації ключами (викликається з `bake_rig_export_fbx.py`) |
| `T_Nina_BaseColor.png`, `SK_Nina.fbx` | атлас 1024×1024 і меш зі скелетом (слоти `M_Nina_Body`, `M_Nina_Face`, `M_Nina_Hair`) |
| `A_Nina_*.fbx` | анімації (лише скелет, на місці) |
| `SK_Nina_preview.png`, `SK_Nina_face_closeup.png`, `SK_Nina_anim_test.png` | рендери з текстурою й авоською в руці |

## Перебудова

```
python gen_nina.py
npx -y sculta-3d eval --strict --scene --out SK_Nina.glb < Nina.sculta
npx -y sculta-3d eval --strict --scene --out Nina_parts.glb < Nina_parts.sculta
npx -y sculta-3d eval --strict --scene --out SM_Nina_Avoska.glb < Nina_Avoska.sculta
& "C:\Program Files\Blender Foundation\Blender 5.3\blender.exe" -b --python bake_rig_export_fbx.py -- SK_Nina.glb T_Nina_BaseColor.png SK_Nina.fbx
```

Успішний прогін:
- `TRIS` до 10 000 (зараз 9 932);
- `JOINTS inside mesh: 22 of 22`;
- `HEAT: … 892` — окремі шматки, що беруть ваги з тіла;
- `SKIRT weights softened`;
- `CAP bone` (зачіска) і два рядки `EYE bone` (по 128 вершин);
- рядки `ANIM …` (27 анімацій);
- `RESULT OK`.

Після прогону видали `__pycache__` тут і в `../Shared`.

## Анімації
Усі 30 fps, на місці. Авоська в C++ продовжує передпліччя, тож у спокої звисає вздовж ноги.

Пози рук узято зі Степана: `arm_st()` переносить його точки на коротші руки Ніни так, щоб напрямки кісток лишилися ті самі.

| Анімація | Кадри | Коли грає (`AYosypClient`) |
|---|---|---|
| `A_Nina_Idle` | 120, цикл | переступає, роззирається, пальцем підсуває окуляри, авоська погойдується |
| `A_Nina_Talk` | 72, цикл | торг: ліва рука долонею вгору, кивує |
| `A_Nina_Angry` | 48, цикл | вдарили: авоська занесена для удару, лівий кулак уперед |
| `A_Nina_Attack` | 30, раз | удар авоською згори |
| `A_Nina_Hit` | 36, раз | отримала удар: голова назад, руки розлетілися |
| `A_Nina_Hopak` | 150, цикл | горілка з салом (`Shared/hopak_anims.py`, k = 1.60/1.75) |
| `A_Nina_RedEyes` | 180, раз (6 с) | хрінівка (`Shared/khrin_anims.py`): очі вискакують і пульсують (масштаб кісток `eye_*`), обмахується долонею; на 3.6 с набирає повітря («а-а-а…»), на 4.6 с — «Апчхи!»: голова смикається вперед, зачіска злітає |
| `A_Nina_Woozy/SitDown/Sit/LieDown/Sleep/GetUp/Shuffle` | — | «синька» від самогону на лавці (`Shared/drunk_sleep_anims.py`) |
| `A_Nina_WallSitDown/WallSit/WallLieDown/WallSleep/WallGetUp` | — | «синька» біля стіни, якщо лавки немає |
| `A_Nina_CounterSitDown/CounterSit/CounterLieDown/CounterSleep/CounterGetUp` | — | «синька» на прилавку 75–115 см заввишки (`Shared/drunk_sleep_anims.py`, `counter=True`, прилавок 100 см): спирається рукою й вилазить, сидить, звісивши ноги, лягає вздовж, злазить |
| `A_Nina_Boil/FireBreath/PanicRun/Dunk/Walk` | — | перцівка (`Shared/fire_anims.py`): зачіска на кістці `cap` злітає, брови (слот `M_Nina_Hair`) чорніють |

## У грі
- **Імпорт:** `scripts/import_nina_ue5.py`. Редактор має бути закритий: запускай через `UnrealEditor-Cmd -run=pythonscript`, без `-AllowCommandletRendering`. Інший варіант — Tools → Execute Python Script у відкритому редакторі.
- **Підключення:** рядок `+Characters=(Key="Client.Nina",…)` у `Config/DefaultGame.ini`, з `RedEyesAnim`. На карті вона вже стоїть (`Client_Nina` у `scripts/build_district_map.py`): кожен `YosypClient` з `ClientId = Nina` стає Ніною.
- **«Синька»:** за спиною Ніни на карті (~4.8 м) — прилавок ятки. Вона каже «Ой, лишенько… голова обертом пішла…», розвертається й іде туди звичайним кроком (`WalkAnim`), приказуючи «Прилягу на прилавку, поки ніхто не бачить…», біля прилавка розвертається спиною, вилазить і спить на ньому (`Counter*Anim` у рядку `Client.Nina`); назад іде так само, обличчям уперед. Репліки — `Data/Clients.csv`.
- **Хрінівка:** як у Степана.
  - Грає `RedEyes`, `EyeRed` у матеріалі обличчя червонить усе око, течуть сльози, на 4.6 с — «Апчхи!», що може влучити в Йосипа.
  - Червоних куль-заглушок немає.
- **Автотести:**
  - `BetterCallYosyp.Orders.ClientCharacter` перевіряє, що Ніна підхоплюється.
  - `BetterCallYosyp.Orders.ClientDrinkFx` перевіряє її кістки очей, `RedEyes`, `EyeRed`, сльози й чих.
  - `BetterCallYosyp.Orders.ClientDrunkCounter` — прилавок 100 см позаду: іде до нього обличчям уперед, розвертається спиною, вилазить, спить, злазить, повертається.
  - `BetterCallYosyp.Orders.ClientMapSpots` — на справжній карті вона знаходить прилавок.
