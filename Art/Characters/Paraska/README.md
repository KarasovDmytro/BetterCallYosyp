# Баба Параска (пілот №2)

Статус: модель, текстура, скелет, ваги, анімації й кошик готові; C++-актор `AYosypVendor` написано. Ні FBX у UE5, ні код ще не перевірено
(імпорт, збірка й автотест — на машині з Unreal).

Пайплайн — **гібрид**: силует у Sculta (як Саня), а в Blender доводиться те, що Sculta робить гірше: складки спідниці
й фартуха, UV-розгортка без перекриттів, візерунки в текстурі, м'які ваги довгої спідниці.

| Файл | Що це |
|---|---|
| `gen_paraska.py` | генератор скриптів Sculta (python3, numpy, scipy); суглоби й пропорції зверху файлу. Пише `Paraska_parts.sculta`, `Paraska.sculta`, `Paraska_Basket.sculta` |
| `Paraska.sculta` | меш `SK_Paraska`: тіло злите (WT=ok, NM=0, 1.55 м, 7 660 трикутників) + прикраси окремими шматками (намисто, крайка з китицями, вишиті манжети); разом 9 612 трикутників |
| `Paraska_parts.sculta`, `Paraska_parts.glb` | той самий персонаж окремими частинами |
| `SK_Paraska.glb` | експорт Sculta (вхід для Blender) |
| `Paraska_Basket.sculta`, `SM_Paraska_Basket.glb` | кошик з овочами, pivot угорі ручки (хват), дно на 36 см нижче |
| `bake_rig_export_fbx.py` | Blender 5.x: складки, UV, деталі в текстуру, запікання атласу, 2 слоти матеріалу, скелет UE5 (23 кістки), ваги, FBX |
| `anim_paraska.py` | анімації ключами (викликається з `bake_rig_export_fbx.py`) |
| `T_Paraska_BaseColor.png` | запечений атлас 1024×1024 |
| `SK_Paraska.fbx` | меш + скелет для імпорту в UE5 (слоти `M_Paraska_Body`, `M_Paraska_Face`) |
| `A_Paraska_Idle/Talk/Angry.fbx` | анімації (лише скелет, на місці) |
| `SK_Paraska_preview.png`, `SK_Paraska_face_closeup.png`, `SK_Paraska_anim_test.png`, `SM_Paraska_Basket_preview.png` | рендери з запеченою текстурою (Workbench) |

Матеріали `face*` (обличчя, очі, брови, рот) йдуть у слот `M_Paraska_Face`, решта — у `M_Paraska_Body`.

## Перебудова

```
python gen_paraska.py
npx -y sculta-3d eval --strict --scene --out SK_Paraska.glb < Paraska.sculta
npx -y sculta-3d eval --strict --scene --out Paraska_parts.glb < Paraska_parts.sculta
npx -y sculta-3d eval --strict --scene --out SM_Paraska_Basket.glb < Paraska_Basket.sculta
& "C:\Program Files\Blender Foundation\Blender 5.3\blender.exe" -b --python bake_rig_export_fbx.py -- SK_Paraska.glb T_Paraska_BaseColor.png SK_Paraska.fbx
```

Наприкінці вивід Blender має містити `JOINTS inside mesh: 22 of 22`, `HEAT: вершин без ваг після Bone Heat: 0`,
`SKIRT weights softened…`, три рядки `ANIM …` і `RESULT OK`.

## Що робить Blender понад Санин скрипт
- **Складки:** вершини спідниці й фартуха нижче 0.66 м зсуваються радіально за синусом кута (9 складок, до 1.1 см на подолі). Трикутників не додається.
- **UV:** розгортка Sculta клала острови кофти й хустки один на одного (хвости хустки запікалися кольором блузки), тому атлас розгортає `Smart UV Project`.
- **Текстура** (проєкція в шейдері, запікання в атлас), українські мотиви: спідниця-плахта (червоно-зелені клітини з ромбами);
  рушниковий орнамент на фартусі; вишиванка в розрізі кофти (червоно-чорні ромби на пазусі); хустка з трояндами й темною каймою з бахромою;
  крайка з жовтими смужками; рум'янець і сиве волосся під хусткою.
- **Прикраси** (коралове намисто, крайка, манжети вишиванки) не зливаються з тілом (union різав би кофту, +2.5 тис. трикутників):
  це окремі шматки того самого меша, і ваги вони копіюють з найближчої точки тіла (`ACCESSORY weights copied…`).
- **Ваги спідниці:** Bone Heat чіпляв подол до гомілок. Для тканини вплив ніг зменшено до 45 %, решту взяв таз,
  тож спідниця не рветься між ногами, а лише злегка йде за стегнами.

## Анімації
`anim_paraska.py`, 30 fps, без ходьби (Параска стоїть за прилавком):

| Анімація | Кадри | Коли грає |
|---|---|---|
| `A_Paraska_Idle` | 96, цикл | стоїть: руки складені на животі, дихає, переступає, роззирається |
| `A_Paraska_Talk` | 72, цикл | торг/розмова: ліва рука на животі, права пояснює долонею вгору, кивує |
| `A_Paraska_Angry` | 54, раз | обурення: сплескує руками вгору, ляскає себе по боках, хитає головою |

## У грі
Імпорт: `scripts/import_paraska_ue5.py` у відкритому редакторі (Tools → Execute Python Script) створює `/Game/Characters/Paraska/`
(SK_Paraska, T_Paraska_BaseColor, M_Paraska_Body, M_Paraska_Face, SM_Paraska_Basket, A_Paraska_Idle/Talk/Angry).

Актор — `AYosypVendor` (`Source/BetterCallYosyp/World/YosypVendor`), ключ арту `Vendor.Paraska` (рядок `+Characters=…` у
`Config/DefaultGame.ini`). Його ставить на карту той, хто веде карту (Таран), за прилавок ринку; інструкція — `docs/ART.md`.
Поведінка: покупка на прилавку поруч — Talk; подушка в пролозі чи спроба купити без грошей — Angry (обличчя трохи червоніє
через `FaceTint`); повертається обличчям до Йосипа. Без імпорту — циліндр 155 см. Автотест: `BetterCallYosyp.World.Vendor`.

## Осі й масштаб
Як у Сані: у Blender персонаж дивиться в −Y, ліва сторона (`_l`) = +X; експорт у сантиметрах (`FBX_SCALE_ALL`), об'єкт скелета `Armature`.
У UE5 Skeletal Mesh дивиться в +Y; `AYosypVendor` повертає меш на −90° по Yaw.
