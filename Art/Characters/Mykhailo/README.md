# Дід Михайло (пілот №3)

Статус: модель, текстура, скелет, ваги, ціпок і шість анімацій готові. Підключено до `AYosypClient` (ключ `Client.Mykhailo`).
Ні FBX в UE5, ні код ще не перевірено: імпорт, збірка й автотести робляться на машині з Unreal.

Пайплайн — гібрид, як у Параски. Силует робиться в Sculta. Blender робить решту: UV `Smart UV Project`, візерунки в текстурі, скелет, ваги й анімації.
Силует за K31: кепка-восьмиклинка, пишні вуса, жилет поверх сорочки, ціпок окремим мешем. Сорочка — вишиванка.

| Файл | Що це |
|---|---|
| `gen_mykhailo.py` | генератор скриптів Sculta (python3, numpy, scipy); суглоби й пропорції зверху файлу. Пише `Mykhailo_parts.sculta`, `Mykhailo.sculta`, `Mykhailo_Cane.sculta` |
| `Mykhailo.sculta` | меш `SK_Mykhailo`: тіло злите (WT=ok, NM=0, 1.65 м) + вишиті манжети окремими кільцями; разом 8 614 трикутників |
| `Mykhailo_parts.sculta`, `Mykhailo_parts.glb` | той самий персонаж окремими частинами |
| `SK_Mykhailo.glb` | експорт Sculta (вхід для Blender) |
| `Mykhailo_Cane.sculta`, `SM_Mykhailo_Cane.glb`, `SM_Mykhailo_Cane_preview.png` | ціпок: півот у хваті, +Z уздовж ціпка, набалдашник над кулаком, кінчик на 73 см від хвату |
| `bake_rig_export_fbx.py` | Blender 5.x: UV, деталі в текстуру, запікання атласу, 2 слоти матеріалу, скелет UE5 (23 кістки), ваги, FBX |
| `anim_mykhailo.py` | анімації ключами (викликається з `bake_rig_export_fbx.py`) |
| `T_Mykhailo_BaseColor.png` | запечений атлас 1024×1024 |
| `SK_Mykhailo.fbx` | меш + скелет для імпорту в UE5 (слоти `M_Mykhailo_Body`, `M_Mykhailo_Face`) |
| `A_Mykhailo_Idle/Talk/Angry/Attack/Hit/Hopak.fbx` | анімації (лише скелет, на місці) |
| `SK_Mykhailo_preview.png`, `SK_Mykhailo_face_closeup.png`, `SK_Mykhailo_anim_test.png` | рендери з запеченою текстурою й ціпком у руці (Workbench) |

Матеріали `face*` (обличчя, очі, брови, рот) йдуть у слот `M_Mykhailo_Face`, решта (зокрема вуса) — у `M_Mykhailo_Body`.

## Перебудова

```
python gen_mykhailo.py
npx -y sculta-3d eval --strict --scene --out SK_Mykhailo.glb < Mykhailo.sculta
npx -y sculta-3d eval --strict --scene --out Mykhailo_parts.glb < Mykhailo_parts.sculta
npx -y sculta-3d eval --strict --scene --out SM_Mykhailo_Cane.glb < Mykhailo_Cane.sculta
& "C:\Program Files\Blender Foundation\Blender 5.3\blender.exe" -b --python bake_rig_export_fbx.py -- SK_Mykhailo.glb T_Mykhailo_BaseColor.png SK_Mykhailo.fbx
```

Наприкінці вивід Blender має містити:
- `JOINTS inside mesh: 22 of 22`;
- `ACCESSORY weights copied…` — вершини, яким Bone Heat не дав ваг: манжети;
- `CANE tip (m): … z=0.0…` — кінчик ціпка на підлозі в Idle;
- шість рядків `ANIM …`;
- `RESULT OK`.

## Текстура
Візерунки проєктуються в шейдері й запікаються в атлас:
- **Вишиванка:** червоно-чорні ромби на пазусі (видно у V-вирізі жилета) і смуга на комірі.
- **Жилет:** темний кант по вирізу й низу, три ґудзики, дві кишені.
- **Кепка:** вісім швів від ґудзика, твід, темніша стрічка.
- **Обличчя:** сиве волосся на потилиці й скронях, червонуватий ніс, рум'янець, щетина, зморшки на лобі.

## Ціпок
Як і дубинка Сані, ціпок кріпиться в C++ на `hand_r` і **продовжує передпліччя**: хват на 10 см за зап'ястям, вісь — від ліктя до зап'ястя.
Тому в Idle і Talk `anim_mykhailo.py` нахиляє передпліччя так, щоб кінчик ціпка (`CANE_GRIP + CANE_LEN` від зап'ястя)
стояв на підлозі. У решті анімацій ціпок піднято. Якщо зміниш довжину ціпка в `gen_mykhailo.py`, зміни й `CANE_LEN` в `anim_mykhailo.py`.

## Анімації
`anim_mykhailo.py`, 30 fps, на місці:

| Анімація | Кадри | Коли грає (`AYosypClient`) |
|---|---|---|
| `A_Mykhailo_Idle` | 96, цикл | стоїть, спирається на ціпок, підкручує вуса лівою рукою, роззирається |
| `A_Mykhailo_Talk` | 72, цикл | поки Йосип торгується саме з ним: ліва рука пояснює долонею вгору, кивує |
| `A_Mykhailo_Angry` | 48, цикл | поки лізе битися: погрожує ціпком, піднятим уперед-угору, ліва рука в боки |
| `A_Mykhailo_Attack` | 30, раз | кожен його удар по Йосипу: замах і удар ціпком згори |
| `A_Mykhailo_Hit` | 36, раз | Йосип ударив його (ЛКМ): голова назад, похитнувся (поле `StunnedAnim`) |
| `A_Mykhailo_Hopak` | 32, цикл | ефект горілки з салом: присядка з викиданням ніг, ціпок над головою |

## У грі
- **Імпорт:** `scripts/import_mykhailo_ue5.py` у відкритому редакторі (Tools → Execute Python Script) створює `/Game/Characters/Mykhailo/`.
- **Підключення:** рядок `+Characters=(Key="Client.Mykhailo",…)` у `Config/DefaultGame.ini`. Карту чіпати не треба: кожен `YosypClient` з `ClientId = Mykhailo` стає анімованим.
- **Поведінка:**
  - повертається обличчям до Йосипа ближче за `FaceRadius`;
  - обличчя червоніє в бійці й синіє від самогону (`FaceTint`);
  - гопак танцює анімацією, а не підскоками циліндра;
  - колізія лишається на прихованому циліндрі-заглушці.
- **Без імпорту** все працює як раніше: циліндр.
- **Автотест:** `BetterCallYosyp.Orders.ClientCharacter`.
- **Обмеження:** кульки-заглушки ефектів напоїв (`YosypDrinkEffectComponent`: синя голова, червоні очі, дим, вогонь) розраховані на голову на висоті 180 см. Михайло нижчий, тож ефекти можуть висіти трохи над ним.

## Осі й масштаб
Як у Сані й Параски: у Blender персонаж дивиться в −Y, ліва сторона (`_l`) = +X. Експорт іде в сантиметрах, об'єкт скелета називається `Armature`.
У UE5 Skeletal Mesh дивиться в +Y; `AYosypClient` повертає меш на −90° по Yaw.
