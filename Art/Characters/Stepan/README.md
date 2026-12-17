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
| `SK_Stepan_preview.png`, `SK_Stepan_face_closeup.png`, `SK_Stepan_anim_test.png`, `SK_Stepan_hopak.png` | рендери з текстурою й барсеткою в руці (гопак — окремо) |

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
| `A_Stepan_RedEyes` | 60, цикл | хрінівка: очі вирячені й пульсують (масштаб кісток `eye_*`), ліва долоня на лобі, голова відкинута, похитується |
| `A_Stepan_Woozy/SitDown/Sit/LieDown/Sleep/GetUp/Shuffle` | — | «синька» від самогону на лавці (`Shared/drunk_sleep_anims.py`) |
| `A_Stepan_WallSitDown/WallSit/WallLieDown/WallSleep/WallGetUp` | — | «синька» біля стіни, якщо лавки немає |
| `A_Stepan_Boil/FireBreath/PanicRun/Dunk/Walk` | — | перцівка (`Shared/fire_anims.py`); кістка `cap` для кашкета, слот `M_Stepan_Hair` для вусів |

## У грі
- **Імпорт:** `scripts/import_stepan_ue5.py`. Редактор має бути закритий: запускай через `UnrealEditor-Cmd -run=pythonscript`, без `-AllowCommandletRendering`, бо з ним комендлет компілює всі шейдери рушія. Інший варіант — Tools → Execute Python Script у відкритому редакторі.
- **Матеріал обличчя:** окрім `FaceTint`, `HeatLevel` і `HeatTint`, має параметр `EyeRed` (0…1). Білки (світлі безбарвні пікселі атласу) змішуються з червоним.
- **Підключення:** рядок `+Characters=(Key="Client.Stepan",…)` у `Config/DefaultGame.ini`, з `RedEyesAnim`. Карту чіпати не треба: кожен `YosypClient` з `ClientId = Stepan` стає Степаном.
- **Хрінівка:** `AYosypClient` грає `RedEyes`, поки триває ефект (`DrinkEffectSeconds`). При цьому:
  - `EyeRed` за пів секунди доходить до 1, а наприкінці спадає;
  - з кісток очей течуть сльози;
  - над головою — «Ох… аж очі на лоба полізли!»;
  - червоні кулі-заглушки не показуються.
- **Автотести:**
  - `BetterCallYosyp.Orders.ClientCharacter` перевіряє, що Степан підхоплюється.
  - `BetterCallYosyp.Orders.ClientDrinkFx` перевіряє кістки очей, `RedEyes`, `EyeRed`, сльози, а також ефекти гопака.
