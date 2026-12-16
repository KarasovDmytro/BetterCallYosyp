# Handoff: генерація 3D-персонажів Better Call Yosyp (Sculta -> Blender 5.3 -> UE5)

Дата: 16.12.2026, стан v4. Проєкт: `C:\Learning\Comp_Games_Development\BetterCallYosyp` (UE 5.8, C++, low-poly, GTX 1650).

## 1. Мета й вихідні дані
- Генеруємо моделі персонажів за GDD (`docs/GDD.txt`, розділ 7.3) інструментом Sculta (headless 3D, npm `sculta-3d`; MCP-сервер кожен підключає сам, інакше CLI `npx -y sculta-3d`).
- Референс: зображення з персонажами (Йосип, Саня, баба Параска, дід Михайло, Колян) і ефектами. Це орієнтир силуету, образу й палітри, не 1-в-1.
- Погоджений контекст (SKED-діалог, ревізія v4): `Art/Characters/KSTAR_character_pipeline.md`; повний журнал: `Art/Characters/_sked_session/`. Документ не генеруємо.

## 2. Ключові рішення (K*, ревізія v4)
- Пілот: Саня (180 см), потім дід Михайло (165 см), баба Параска (155 см). Після Сані користувач сам перевіряє масштаб і ретаргет у UE5, і лише потім решта.
- Вихід: риговані моделі (анімації пізніше), скелет з іменами й ієрархією UE5 Mannequin, ретаргет через IK Retargeter.
- **Ригінг повністю автоматичний у Blender 5.3** скриптом `bake_rig_export_fbx.py`; AccuRIG і Mixamo не використовуються.
- Вимоги до моделі: A-поза 38 градусів, гуманоїдні пропорції, 2-3 edge loops на суглобах, mitten hands (без пальців), pivot (0,0,0) між стопами, 1 м = 100 см в UE5, **8 000-10 000 трикутників**, 1 текстура 1024x1024 PNG (атлас, UV зі Sculta, запікання в Blender), окремий слот матеріалу для обличчя.
- Дрібні деталі (напис ПОЛІЦІЯ, смуги, кокарда, візерунки) йдуть у текстуру, геометрією лише силует. Стиль: чистий стилізований low-poly (Schedule I, Overcooked), smooth за кутом 50 градусів.
- Пропси (дубинка, кошик, ціпок) окремими мешами, pivot у хваті. Іменування: `SK_Sanya`, `T_Sanya_BaseColor.png`, `SM_Sanya_Baton` (аналогічно Paraska, Mykhailo).
- Файли лежать у `Art/Characters/<Name>/` поза `Content/`; `.uasset` не редагуємо, імпорт у UE5 (`Content/Characters/<Name>/`) робить людина вручну. Бінарні файли йдуть через Git LFS.
- **Орієнтація:** у Sculta й Blender персонаж дивиться в −Y, ліва сторона (`_l`) = +X. Skeletal Mesh в UE5 дивиться в **+Y**, як SK_Mannequin; Character Blueprint повертає меш на −90° по Yaw.
- Без blendshapes і виразів обличчя в першій ітерації; ефекти напоїв робляться матеріалами й VFX в UE5.

## 3. Що зроблено (Саня v4, `Art/Characters/Sanya/`)
1. Геометрія: злитий меш `SK_Sanya`, WT=ok, NM=0, 1.80 м, UV-атлас, 9 796 трикутників у FBX. У v4 виправлено: козирок (напівовал з-під околиша, нахил донизу), плечі (жилет як безрукавка з проймою), окуляри-авіатори з золотистою оправою. Дубинка `SM_Sanya_Baton` окремо.
   - Генератор `gen_sanya.py` (numpy, scipy) пише `Sanya_parts.sculta` і `Sanya.sculta` поруч із собою (раніше писав `sanya.sculta`, що на Windows перезаписувало б злитий файл).
2. Текстура: у `bake_rig_export_fbx.py` деталі проєктуються в шейдері й запікаються в атлас: світловідбивні смуги й ПОЛІЦІЯ на жилеті (спина й груди, джерело `T_Sanya_Decal_Police.png`), темний околиш і золота кокарда.
3. Автоматичний ригінг у Blender 5.3 (`bake_rig_export_fbx.py`): імпорт GLB, деталі й запікання Base Color 1024, 2 слоти (`M_Sanya_Body`, `M_Sanya_Face`), скелет `root` + 22 кістки (pelvis, spine_01..03, neck_01, head, clavicle/upperarm/lowerarm/hand, thigh/calf/foot/ball _l/_r), перевірка, що всі суглоби всередині меша, Automatic Weights, експорт FBX.
   - Bone Heat не знаходить розв'язку на масштабі 1.8 м (у v3 це мовчки ламало ваги: усі вершини діставали запасні ваги за відстанню). Тепер ваги рахуються на тимчасовій зварній копії меша й скелета, збільшеній у 10 разів, і переносяться на оригінал.
   - FBX: `object_types={'ARMATURE','MESH'}`, `add_leaf_bones=False`, `use_armature_deform_only=True`, осі −Z вперед / Y вгору, `FBX_SCALE_ALL`; об'єкт скелета `Armature` (щоб UE не додав зайву кореневу кістку); усі шляхи через `os.path.abspath`.
   - Застарілий `bake_and_export_fbx.py` видалено.
4. Команда (PowerShell у папці Sanya):
   `& "C:\Program Files\Blender Foundation\Blender 5.3\blender.exe" -b --python bake_rig_export_fbx.py -- SK_Sanya.glb T_Sanya_BaseColor.png SK_Sanya.fbx`
   Очікуваний вивід: `JOINTS inside mesh: 22 of 22`, `HEAT: вершин без ваг після Bone Heat: 0`, `RESULT OK`.

## 4. Що перевірено, а що ні
- Перевірено в Blender 5.3.1 як Python-модулі (`pip install bpy==5.3.1`, Linux): скрипт до `RESULT OK`; FBX імпортується назад із зростом 1.80 м, масштабом об'єктів 1, одним коренем `root`, 23 кістками; рендер із запеченою текстурою (`SK_Sanya_preview.png`, `SK_Sanya_face_closeup.png`); тест поз (`SK_Sanya_pose_test.png`): лікті, коліна, підняте плече, нахил, поворот голови без розривів.
- НЕ перевірено: запуск на `blender.exe` користувача (Windows); імпорт у UE5 (зріст поруч із Mannequin, напрямок +Y, відсутність зайвої кістки); IK Retargeter на SK_Mannequin.
- Відомі дрібниці: кокарда на атласі 1024 трохи піксельна зблизька; меш близько до верхньої межі бюджету.

## 5. Наступні кроки
1. Саню інтегровано в код поверх системи арту колеги (#11, `Core/YosypArtSettings`): Yosyp Art → Characters (`FYosypCharacterArtEntry`, ключ `Police`), `AYosypPolice` (Skeletal Mesh у капсулі, дубинка на `hand_r`, `FaceTint` за станом, анімації за станом і швидкістю; без імпорту — статичний Art або циліндр), автотест арту доповнено. Анімації (Idle, Walk, Run, Attack, Stunned, Suspicious) — `anim_sanya.py`, ключами в Blender. Скрипт імпорту: `scripts/import_sanya_ue5.py`. Не скомпільовано й не запущено в UE: перевіряє користувач.
2. Перевірка в UE5: `git lfs pull`, збірка, запуск скрипта імпорту; зріст 180 см, обличчя вперед, дубинка в правій руці, патрульні на `L_Prototype` — Сані, ходять/біжать без ковзання ступнів, б'ють, хитаються оглушені, гладять вуса при підозрі; автотести `BetterCallYosyp.Police` і `BetterCallYosyp.Art`.
3. Після схвалення Сані: дід Михайло, потім баба Параска (ті самі правила; `gen_sanya.py` і `bake_rig_export_fbx.py` як шаблони; у скрипті ригінгу оновити координати суглобів і масштаб `K` під нову висоту, деталі текстури під персонажа).
4. Анімації: перша версія для Сані зроблена (Q7 закрито для пілота). Далі: плавне змішування станів (Anim Blueprint або C++ проксі), анімації для клієнтів (Михайло, Параска) і підключення Characters в `AYosypClient`.

## 5a. Баба Параска (16.12.2026)
- Зроблено гібридом: силует у Sculta (`gen_paraska.py`), у Blender (`Paraska/bake_rig_export_fbx.py`) складки спідниці, UV `Smart UV Project`, візерунки в текстурі, м'які ваги спідниці; 155 см, 7 660 трикутників, `RESULT OK` на `blender.exe` 5.3 (Windows).
- Анімації `anim_paraska.py`: Idle (руки на животі), Talk (торг), Angry (обурення, раз). Кошик `SM_Paraska_Basket` окремо, на прилавок.
- Код: `AYosypVendor` (ключ `Vendor.Paraska`), поля `TalkAnim`/`AngryAnim` у `FYosypCharacterArtEntry`, реакції з `AYosypShopItem`, автотест `BetterCallYosyp.World.Vendor`, імпорт `scripts/import_paraska_ue5.py`.
- НЕ перевірено: збірка C++ і автотест (Unreal не встановлено на машині, де це писалося), імпорт у UE5, постановка актора на карту (робить Таран).
- Біг Сані перероблено (чоловічий: корпус уперед, руки під 90° уздовж тіла, коліно вгору; 344 см/с), «придивляння» — лівою рукою.

## 5b. Параска українізована й дід Михайло (16.12.2026)
- Параска: плахта, рушниковий орнамент, вишиванка, хустка з трояндами (текстура), коралове намисто, крайка з китицями, вишиті манжети (окремі шматки меша, ваги копіюються з тіла). 9 612 трикутників, `RESULT OK`.
- Михайло: 165 см, 8 614 трикутників, кепка-восьмиклинка, вуса, жилет поверх вишиванки; ціпок `SM_Mykhailo_Cane`; анімації Idle (підкручує вуса), Talk, Angry, Attack, Hit, Hopak; `RESULT OK`.
- Код: `AYosypClient` читає Characters (`Client.<ClientId>`), поле `HopakAnim`, автотест `BetterCallYosyp.Orders.ClientCharacter`, імпорт `scripts/import_mykhailo_ue5.py`.
- НЕ перевірено: збірка C++, автотести, імпорт у UE5. Ефекти напоїв-заглушки (`YosypDrinkEffectComponent`) розраховані на голову на висоті 180 см.

## 6. Промпт для нового чату
Скопіюй у новий чат із підключеною папкою `C:\Learning\Comp_Games_Development`:

---
Привіт! Продовжуємо роботу над 3D-моделями персонажів для гри Better Call Yosyp. Спочатку прочитай усе, що ми напрацювали, і лише потім відповідай:
1. `BetterCallYosyp/Art/Characters/HANDOFF_Sanya_character_pipeline.md` (підсумок, рішення, стан, наступні кроки);
2. `BetterCallYosyp/Art/Characters/KSTAR_character_pipeline.md` та `Art/Characters/_sked_session/` (погоджений K* і журнал SKED-діалогу, лише як контекст, документ не потрібен);
3. `BetterCallYosyp/Art/Characters/Sanya/` (README.md, Sanya.sculta, gen_sanya.py, bake_rig_export_fbx.py, превʼю `SK_Sanya_preview.png`, `SK_Sanya_face_closeup.png`, `SK_Sanya_pose_test.png`);
4. `BetterCallYosyp/CLAUDE.md` (розділ «Персонажі») і `docs/GDD.txt` (розділ 7.3 про персонажів, розділ 8.1 про стиль).
Потім коротко (5-7 речень) перекажи мені: яка ціль, що вже зроблено для Сані, що не перевірено й які наступні кроки. Не починай генерацію, поки я не підтвердила/підтвердив твоє розуміння. Нічого в проєкті не змінюй без мого прохання, `.uasset` не чіпай. Якщо Sculta не підключено як MCP, користуйся CLI: `npx -y sculta-3d`. Blender 5.3 стоїть у мене в `C:\Program Files\Blender Foundation\Blender 5.3\blender.exe`; ти не можеш його запустити з Linux-оболонки, тож давай мені готову команду або перевіряй скрипти через `pip install bpy==5.3.1`.
Моє перше завдання: [допиши, наприклад: «я імпортував Саню в UE5, ось що бачу: ...» або «переходимо до діда Михайла»].
---
