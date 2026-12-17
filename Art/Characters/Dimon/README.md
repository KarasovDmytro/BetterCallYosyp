# Дімон, студент (клієнт)

Статус: модель, текстура, скелет, ваги, банка енергетика й анімації готові. Імпортовано в `/Game/Characters/Dimon/`.
Підключено до `AYosypClient` (ключ `Client.Dimon`). Автотести проходять.

Хто він (GDD, `Data/Clients.csv`): студент, низький бюджет, любить медову з перцем («дим з вух»), спокійний,
приходить уночі (стоїть біля входу в клуб), потрібна репутація 10.

Пайплайн — як у Степана (`Art/Characters/Stepan/README.md`). Силует робиться в Sculta, решта — у Blender:
UV, деталі в текстурі, скелет, ваги й анімації. Креслення — у пропорціях Степана, `fin()` збільшує його до 1.78 м
(`K = 1.78 / 1.75`): суглоби ті самі, тож пози Степана беруться з множенням точок на `K`.

**Вигляд:** худий, трохи розхлябаний, 178 см.
- Синій спортивний костюм: олімпійка до стегон, розстебнута до грудей (видно білу футболку), капюшон на спині, штани.
- Три білі лампаси на рукавах, бокових швах і штанинах.
- Білі кросівки з сірою підошвою.
- Чорна кепка задом наперед (логотип дивиться назад), з-під неї русявий чубчик. Кепка — окремі шматки меша (`cap`, `capbutton`, `visor` в `acc`, не в `union`), тож голова під нею ціла, а маківка в текстурі — коротке русяве волосся: коли кепка злітає (хрінівка, перцівка), Дімон не лисий і голова не порожня.
- Трохи відстовбурчені вуха, рум'янець, рідка щетина на підборідді.
- Рюкзак на лівому плечі (одна лямка).
- У правій руці банка енергетика.

Очі — окремі шматки меша з білками й сіро-зеленими райдужками. Кожне око на своїй кістці (`eye_l`, `eye_r`, дочірні `head`).

| Файл | Що це |
|---|---|
| `gen_dimon.py` | генератор скриптів Sculta (python3, numpy, scipy); пише `Dimon_parts.sculta`, `Dimon.sculta`, `Dimon_Can.sculta` |
| `Dimon.sculta`, `SK_Dimon.glb` | меш `SK_Dimon` (WT=ok, 1.79 м) і окремі білки очей `eyeR`, `eyeL`, рюкзак `backpack`, лямка `strap` |
| `Dimon_parts.sculta`, `Dimon_parts.glb` | той самий персонаж окремими частинами |
| `Dimon_Can.sculta`, `SM_Dimon_Can.glb`, `SM_Dimon_Can_preview.png` | банка 0.5 л: півот у хваті, +Z уздовж передпліччя, кришка назовні на 8.6 см від хвату |
| `bake_rig_export_fbx.py` | Blender 5.x: UV, деталі в текстуру, атлас, 3 слоти матеріалу, скелет UE5, ваги, рюкзак на хребті, кістки `cap`, `eye_l`, `eye_r`, маска очей у кольорі вершин, FBX |
| `anim_dimon.py` | анімації ключами (викликається з `bake_rig_export_fbx.py`) |
| `T_Dimon_BaseColor.png`, `SK_Dimon.fbx` | атлас 1024×1024 і меш зі скелетом (слоти `M_Dimon_Body`, `M_Dimon_Face`, `M_Dimon_Hair`) |
| `A_Dimon_*.fbx` | анімації (лише скелет, на місці) |
| `SK_Dimon_preview.png`, `SK_Dimon_face_closeup.png`, `SK_Dimon_anim_test.png` | рендери з текстурою й банкою в руці |

## Перебудова

```
python gen_dimon.py
npx -y sculta-3d eval --strict --scene --out SK_Dimon.glb < Dimon.sculta
npx -y sculta-3d eval --strict --scene --out Dimon_parts.glb < Dimon_parts.sculta
npx -y sculta-3d eval --strict --out SM_Dimon_Can.glb < Dimon_Can.sculta
& "C:\Program Files\Blender Foundation\Blender 5.3\blender.exe" -b --python bake_rig_export_fbx.py -- SK_Dimon.glb T_Dimon_BaseColor.png SK_Dimon.fbx
```

Успішний прогін:
- `JOINTS inside mesh: 22 of 22`;
- `HEAT: … 0`;
- `BACKPACK …`, `STRAP …`, `CAP bone` і два рядки `EYE bone` (по 128 вершин), `EYEMASK 256 vertices`;
- `CAN lid … gap` близько 0.02 (кришка банки біля рота, коли відпиває в Idle);
- рядки `ANIM …` (25 анімацій);
- `RESULT OK`.

Після прогону видали `__pycache__` тут і в `../Shared`, а також `SK_Dimon.fbm`.

## Анімації
Усі 30 fps, на місці. Банка в C++ продовжує передпліччя: у спокої кришкою донизу вздовж ноги.
Корпус рюкзака зважений лише на `spine_02/spine_03`, лямка — на `spine_03` (згори трохи на `clavicle_l`), щоб не тягнулися за рукою.

| Анімація | Кадри | Коли грає (`AYosypClient`) |
|---|---|---|
| `A_Dimon_Idle` | 120, цикл | ліва рука в кишені, кивує в такт музиці з клубу, раз за цикл відпиває з банки (голова назад) |
| `A_Dimon_Talk` | 72, цикл | торг: ліва рука долонею вгору, кивує |
| `A_Dimon_Angry` | 48, цикл | вдарили: банка занесена для удару, лівий кулак уперед |
| `A_Dimon_Attack` | 30, раз | удар банкою згори |
| `A_Dimon_Hit` | 36, раз | отримав удар: голова назад, руки розлетілися |
| `A_Dimon_Hopak` | 150, цикл | горілка з салом (`Shared/hopak_anims.py`, k = 1.78/1.75) |
| `A_Dimon_RedEyes` | 180, раз (6 с) | хрінівка (`Shared/khrin_anims.py`): очі вискакують, обмахує рот долонею; «Апчхи!» на 4.6 с, кепка злітає |
| `A_Dimon_EarSmoke` | 180, раз (6 с) | медова з перцем (`Shared/kettle_anims.py`): «чайник» — заціпенів, щоки надуваються (кістка `head` більшає), затискає вуха, тричі підстрибує, поки з вух б'є пара (1.6–4.6 с), на 4.7 с нахиляється й видихає «Фу-у-ух!» |
| `A_Dimon_Woozy/SitDown/Sit/LieDown/Sleep/GetUp/Shuffle` | — | «синька» від самогону на лавці (`Shared/drunk_sleep_anims.py`) |
| `A_Dimon_WallSitDown/WallSit/WallLieDown/WallSleep/WallGetUp` | — | «синька» біля стіни, якщо лавки немає |
| `A_Dimon_Boil/FireBreath/PanicRun/Dunk/Walk` | — | перцівка (`Shared/fire_anims.py`): кепка на кістці `cap` злітає, брови й чубчик (слот `M_Dimon_Hair`) чорніють |

## У грі
- **Імпорт:** `scripts/import_dimon_ue5.py`. Редактор має бути закритий: запускай через `UnrealEditor-Cmd -run=pythonscript`, без `-AllowCommandletRendering`. Інший варіант — Tools → Execute Python Script у відкритому редакторі.
- **Підключення:** рядок `+Characters=(Key="Client.Dimon",…)` у `Config/DefaultGame.ini`, з `RedEyesAnim` і `EarSmokeAnim`. На карті він уже стоїть (`Client_Dimon` у `scripts/build_district_map.py`, біля входу в клуб): кожен `YosypClient` з `ClientId = Dimon` стає Дімоном.
- **Самогон («синька»):** «Ого… це тобі не енергетик… мене штормить…» (`Data/Clients.csv`). Лавки за ним немає (44-сантиметровий цоколь клубу з 10 см до стіни — не лавка, `BenchMinDepth`), тож іде обличчям уперед до стіни клубу (~1.2 м), «Покимарю хвилинку, а тоді на пари…», сідає під неї на землю й засинає (`Wall*Anim`).
- **Медова з перцем («чайник», `AYosypClient::TickKettle`, `Orders/YosypClientDrinkFx.cpp`):**
  - грає `EarSmoke` один раз на весь ефект;
  - обличчя червоніє від шиї до маківки (`HeatLevel`, як у перцівки), після видиху блідне;
  - з `KettleJetStart` до `KettleJetEnd` з обох вух б'ють струмені пари; на `KettleExhaleTime` — хмарка з рота;
  - над головою — «Ух… пече-е-е…», «Ф'Ю-Ю-Ю-Ю-Ю!», «Фу-у-ух… аж пара з вух пішла!»;
  - сірих куль-заглушок немає (`SetShowStubSmoke(false)`).
- **Хрінівка:** як у Степана — усе око червоніє (`EyeRed`), сльози, «Апчхи!», що може влучити в Йосипа.
- **Автотести:**
  - `BetterCallYosyp.Orders.ClientCharacter` перевіряє, що Дімон підхоплюється.
  - `BetterCallYosyp.Orders.ClientDrinkFx` перевіряє його очі, хрінівку й «чайник» (анімація, `HeatLevel`, пара з вух, репліки, видих, повернення до Idle).
