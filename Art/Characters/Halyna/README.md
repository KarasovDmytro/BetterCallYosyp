# Halyna (`Галина Петрівна`)

Продавчиня з магазину обладнання, спокійна клієнтка (`Budget = Medium`, улюблене — звичайний самогон `Samohon`, період — `Day` 11:00–17:00, точка — `Client_Halyna` біля прилавка `District_ShopEquipment_Counter` на `(-1200, -680, 0)`).

## Параметри моделі
- **Зріст:** `1.66 м` (`166.0 см` у UE5, A-поза `38°`, обличчям до `-Y`, ліворуч `+X`, опора `(0, 0, 0)` між стопами).
- **Силует:** бірюзовий халат продавчині до колін із білим відкладним коміром, білим поясом, манжетами 3/4 (нижче відкриті передпліччя), накладними кишенями, бейджиком із червоною ручкою на грудях; каштановий начіс і пучок позаду (`head`), накрохмалений білий чепчик-кокошник (`cap`), перлинні сережки, темно-вишневі туфлі.
- **Проп у правій руці (`hand_r`):** `SM_Halyna_Abacus` — дерев'яна рахівниця зі спицями та двоколірними кісточками (півот у хваті, `+Z` униз уздовж руки).
- **Слоти матеріалів:** `M_Halyna_Body`, `M_Halyna_Face` (`FaceTint`, `HeatLevel`/`HeatTint`, `EyeRed`), `M_Halyna_Hair` (`Soot`).
- **Додаткові кістки:** `cap` (чепчик підскакує у `Boil` та на чих у `RedEyes`), `eye_l` / `eye_r` (очі вирячуються у `RedEyes` із `EyeMask` у кольорі вершин).

## Анімації (29 шт., 30 fps, in-place)
- Базові та бій: `Idle`, `Talk`, `Angry`, `Attack`, `Hit`
- Горілка з салом: `Hopak`
- Хрінівка: `RedEyes` (180 кадрів, із чхом)
- Самогон («синька»): `Woozy`, `Shuffle`, `SitDown`, `Sit`, `LieDown`, `Sleep`, `GetUp`, `WallSitDown`, `WallSit`, `WallLieDown`, `WallSleep`, `WallGetUp`, `CounterSitDown`, `CounterSit`, `CounterLieDown`, `CounterSleep`, `CounterGetUp`
- Перцівка: `Boil`, `FireBreath`, `PanicRun`, `Dunk`, `Walk`

## Збірка й імпорт у UE5
```powershell
python gen_halyna.py
sculta.cmd eval --strict --scene --out SK_Halyna.glb Halyna.sculta
sculta.cmd eval --strict --scene --out SM_Halyna_Abacus.glb Halyna_Abacus.sculta
& "C:\Program Files\Blender Foundation\Blender 5.3\blender.exe" -b --python bake_rig_export_fbx.py -- SK_Halyna.glb T_Halyna_BaseColor.png SK_Halyna.fbx
& "C:\Users\maksk\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" ..\..\..\BetterCallYosyp.uproject -run=pythonscript -script=..\..\..\scripts\import_halyna_ue5.py -unattended -nosplash -nullrhi -stdout -FullStdOutLogOutput
```
