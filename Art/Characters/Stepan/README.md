# Степан, водій маршрутки (клієнт)

Статус: модель, текстура, скелет, ваги, барсетка й анімації готові. Імпортовано в `/Game/Characters/Stepan/`.
Підключено до `AYosypClient` (ключ `Client.Stepan`). Автотести проходять.

Хто він (GDD, `Data/Clients.csv`): водій маршрутки, середній бюджет, любить хрінівку («очі на лоба»), спокійний,
приходить увечері між рейсами, потрібна репутація 10.

Пайплайн — як у Коляна (`Art/Characters/Kolyan/README.md`). Силует робиться в Sculta, решта — у Blender:
UV, деталі в текстурі, скелет, ваги й анімації.

**Вигляд:** худорлявий, трохи сутулий, 175 см.
- Чорна шкірянка до стегон, розстебнута згори. Видно сірий светр із ромбами й горлом.
- Темні штани зі стрілками, гострі чорні черевики.
- Коричневий шкіряний кашкет.
- Пишні чорні вуса, бакенбарди, синюшна щетина, мішки під очима.
- Годинник на лівому зап'ясті.
- У правій руці барсетка з ключами від маршрутки на кільці.

Очі — окремі шматки меша з білками й карими зіницями. Кожне око на своїй кістці (`eye_l`, `eye_r`, дочірні `head`).

| Файл | Що це |
|---|---|
| `gen_stepan.py` | генератор скриптів Sculta (python3, numpy, scipy); пише `Stepan_parts.sculta`, `Stepan.sculta`, `Stepan_Bag.sculta` |
| `Stepan.sculta`, `SK_Stepan.glb` | меш `SK_Stepan` (WT=ok, 1.76 м) і окремі білки очей `eyeR`, `eyeL` |
| `Stepan_parts.sculta`, `Stepan_parts.glb` | той самий персонаж окремими частинами |
| `Stepan_Bag.sculta`, `SM_Stepan_Bag.glb`, `SM_Stepan_Bag_preview.png` | барсетка: півот у хваті, +Z уздовж передпліччя (звисає з кулака), низ на 22 см від хвату |
| `bake_rig_export_fbx.py` | Blender 5.x: UV, деталі в текстуру, атлас, 3 слоти матеріалу, скелет UE5, ваги, кістки `cap`, `eye_l`, `eye_r`, FBX |
| `anim_stepan.py` | анімації ключами (викликається з `bake_rig_export_fbx.py`) |
| `T_Stepan_BaseColor.png`, `SK_Stepan.fbx` | атлас 1024×1024 і меш зі скелетом (слоти `M_Stepan_Body`, `M_Stepan_Face`, `M_Stepan_Hair`) |
| `A_Stepan_*.fbx` | анімації (лише скелет, на місці) |
| `SK_Stepan_preview.png`, `SK_Stepan_face_closeup.png`, `SK_Stepan_anim_test.png`, `SK_Stepan_hopak.png`, `SK_Stepan_trip.png` | рендери з текстурою й барсеткою в руці (гопак і перечіпування — окремо) |

## Перебудова

```
python gen_stepan.py
npx -y sculta-3d eval --strict --scene --out SK_Stepan.glb < Stepan.sculta
npx -y sculta-3d eval --strict --scene --out Stepan_parts.glb < Stepan_parts.sculta
npx -y sculta-3d eval --strict --scene --out SM_Stepan_Bag.glb < Stepan_Bag.sculta
& "C:\Program Files\Blender Foundation\Blender 5.3\blender.exe" -b --python bake_rig_export_fbx.py -- SK_Stepan.glb T_Stepan_BaseColor.png SK_Stepan.fbx
```

Успішний прогін:
- `JOINTS inside mesh: 22 of 22`;
- `HEAT: … 0`;
- `CAP bone` і два рядки `EYE bone` (по 128 вершин);
- рядки `ANIM …` (27 анімацій);
- `RESULT OK`.

Після прогону видали `__pycache__` тут і в `../Shared`.

## Анімації
Усі 30 fps, на місці. Барсетка в C++ продовжує передпліччя, тож у спокої звисає вздовж ноги.
Масштаб ключується для всіх кісток: інакше вирячені в `RedEyes` очі лишилися б такими в інших FBX.

| Анімація | Кадри | Коли грає (`AYosypClient`) |
|---|---|---|
| `A_Stepan_Idle` | 120, цикл | переступає, поглядає на годинник на лівій руці, барсетка погойдується |
| `A_Stepan_Talk` | 72, цикл | торг: ліва рука долонею вгору, кивує |
| `A_Stepan_Angry` | 48, цикл | вдарили: барсетка занесена для удару, лівий кулак уперед |
| `A_Stepan_Attack` | 30, раз | удар барсеткою згори |
| `A_Stepan_Hit` | 36, раз | отримав удар: голова назад, руки розлетілися |
| `A_Stepan_Hopak` | 150, цикл | горілка з салом (`Shared/hopak_anims.py`): присядка з викиданням ніг і розкинутими руками, тупцювання з барсеткою над головою, розгін і стрибок-розніжка, приземлення в присядку |
| `A_Stepan_RedEyes` | 180, раз (6 с) | хрінівка (`Shared/khrin_anims.py`): очі вискакують і пульсують (масштаб кісток `eye_*`), ліва долоня на лобі; на 3.6 с набирає повітря («а-а-а…»), на 4.6 с — «Апчхи!»: голова смикається вперед, кашкет злітає |
| `A_Stepan_Woozy/SitDown/Sit/LieDown/Sleep/GetUp/Shuffle` | — | «синька» від самогону на лавці (`Shared/drunk_sleep_anims.py`) |
| `A_Stepan_WallSitDown/WallSit/WallLieDown/WallSleep/WallGetUp` | — | «синька» біля стіни, якщо лавки немає |
| `A_Stepan_TripFall` | 54, раз | «синька» біля зупинки (`Shared/drunk_sleep_anims.py`, `trip=True`): задкуючи, чіпляє п'ятою край підлоги зупинки (виступ 8 см), махає руками й гепається на неї, спершись на руки, трусить головою |
| `A_Stepan_TripSit/TripLieDown/TripSleep/TripGetUp` | 90 / 40 / 90 / 60 | сидить на краю виступу, згорбившись, і куняє; відкидається на спину головою в зупинку; спить, хропе; підводиться над тим самим місцем |

На карті за спиною Степана (~3 м) — зупинка з лавкою: після самогону він задкує туди й спить на лавці (пошук лавки — до 500 см позаду).
| `A_Stepan_Boil/FireBreath/PanicRun/Dunk/Walk` | — | перцівка (`Shared/fire_anims.py`); кістка `cap` для кашкета, слот `M_Stepan_Hair` для вусів |

## У грі
- **Імпорт:** `scripts/import_stepan_ue5.py`. Редактор має бути закритий: запускай через `UnrealEditor-Cmd -run=pythonscript`, без `-AllowCommandletRendering`, бо з ним комендлет компілює всі шейдери рушія. Інший варіант — Tools → Execute Python Script у відкритому редакторі.
- **Матеріал обличчя:** окрім `FaceTint`, `HeatLevel` і `HeatTint`, має параметр `EyeRed` (0…1). Усе око (білок, райдужка, зіниця) червоніє: маска — червоний канал кольору вершин, який `bake_rig_export_fbx.py` (розділ 5d) ставить у 1 на вершинах очей; імпорт бере колір вершин (`VertexColorImportOption.REPLACE`).
- **Підключення:** рядок `+Characters=(Key="Client.Stepan",…)` у `Config/DefaultGame.ini`, з `RedEyesAnim`. Карту чіпати не треба: кожен `YosypClient` з `ClientId = Stepan` стає Степаном.
- **Самогон («синька»):**
  - репліки свої (`Data/Clients.csv`): «Ох… маршрутка в очах двоїться… ні, троїться…», потім «Посиджу на зупинці, рейс почекаю…»;
  - задкує до зупинки, але за 1.25 м позаду перечіплюється через край її підлоги (`AYosypClient::FindTripLedge`: виступ `TripMinStep…TripMaxStep` з рівним місцем за ним, `Trip*Anim` у рядку `Client.Stepan`);
  - «Ой-ой-ой… БАБАХ!» (`TripSpeech`), сидить на виступі й бурчить «Хто тут поставив цю сходинку…» (`TripSitSpeech`), лягає на спину на підлогу зупинки й спить, потім підводиться й іде на своє місце.
- **Хрінівка:** `AYosypClient` грає `RedEyes` один раз, поки триває ефект (`DrinkEffectSeconds`). При цьому:
  - `EyeRed` за пів секунди доходить до 1, а наприкінці спадає;
  - сльози б'ють двома фонтанчиками, а перед чихом лише капають;
  - над головою — «Ох… аж очі на лоба полізли!», потім «А… а-а… а-а-а…» і «А-А-АПЧХИ-И-И!» (`SneezeTime`);
  - чих (`AYosypClient::Sneeze`) — бризки з носа; якщо Йосип попереду ближче за `SneezeRange` у конусі `SneezeHalfAngle`, його відкидає (`KhrinivkaKnockback`) і на `KhrinivkaTearsSeconds` очі застилають сльози (`UYosypHandsComponent::PlayTears`: розмиття камери, краплі на HUD);
  - червоні кулі-заглушки не показуються.
- **Автотести:**
  - `BetterCallYosyp.Orders.ClientCharacter` перевіряє, що Степан підхоплюється.
  - `BetterCallYosyp.Orders.ClientDrinkFx` перевіряє кістки очей, маску в кольорі вершин, `RedEyes`, `EyeRed`, сльози, чих і влучання чихом у Йосипа, а також ефекти гопака.
  - `BetterCallYosyp.Orders.ClientMapSpots` перевіряє, що на справжній карті Степан перечіплюється через підлогу зупинки, сидить на ній і засинає.
