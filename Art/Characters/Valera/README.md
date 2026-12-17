# Валера, працівник місцевого заводу (клієнт)

Статус: модель, текстура-атлас, скелет UE5, слюсарний молоток, усі 24 анімації (`A_Valera_*.fbx`) імпортовано в `/Game/Characters/Valera/` і підключено до `AYosypClient` (`Client.Valera` у `Config/DefaultGame.ini`).

Хто він (GDD, `Data/Clients.csv`): працівник місцевого заводу, середній бюджет, любить перцівку («самовар» + вогонь з рота), запальний, з'являється ввечері після зміни, потрібна репутація 25.

Пайплайн — як у Коляна та Степана (`Art/Characters/Stepan/README.md`): силует у Sculta, UV/деталі/скелет/ваги/анімації в Blender 5.3.

**Вигляд:** кремезний, широкоплечий, 178 см.
- Жовта захисна каска з ребром жорсткості, козирком і заводською емблемою (окрема кістка `cap` для перцівки).
- Темно-сіро-зелена роба з помаранчевою сигнальною кокеткою, світловідбивними смугами, нагрудними кишенями, закоченими до середини передпліччя рукавами та плямами мастила.
- Сіра майка в рубчик під розстебнутим коміром.
- Темні робочі штани з наколінниками (помаранчева строчка) та масивні черевики зі сталевими носками.
- Суворі зведені брови, густі рудувато-каштанові вуса-щітка, щетина, мазут на правій щоці та татуювання-шестерня на лівому передпліччі.
- У правій руці (`hand_r`) слюсарний молоток `SM_Valera_Hammer`.
- Очі (`eye_l`, `eye_r`) — окремі шматки меша з білками та сіро-блакитною райдужкою під ефект хрінівки.

| Файл | Що це |
|---|---|
| `gen_valera.py` | генератор скриптів Sculta (python3, numpy, scipy); пише `Valera_parts.sculta`, `Valera.sculta`, `Valera_Hammer.sculta` |
| `Valera.sculta`, `SK_Valera.glb` | меш `SK_Valera` (8 830 фейсів у тілі + по 140 в `eyeL`/`eyeR`, `WT=ok`, `NM=0`, 1.78 м) |
| `Valera_parts.sculta`, `Valera_parts.glb` | той самий персонаж окремими частинами (30 частин) |
| `Valera_Hammer.sculta`, `SM_Valera_Hammer.glb`, `SM_Valera_Hammer_preview.png` | слюсарний молоток: півот у хваті, вісь `+Z` уздовж ручки (~42 см габарит) |
| `bake_rig_export_fbx.py` | Blender 5.x: UV, деталі в текстуру, атлас 1024×1024, 3 слоти матеріалу, скелет UE5 (23 кістки + `cap`, `eye_l`, `eye_r`), ваги, FBX |
| `anim_valera.py` | генератор 24 анімацій ключами (викликається з `bake_rig_export_fbx.py`) |
| `render_preview.py`, `render_anim_test.py` | Blender Cycles: рендер прев'ю (`SK_Valera_preview.png`, `SK_Valera_face_closeup.png`) та контрольних листів (`SK_Valera_anim_test.png`, `SK_Valera_hopak.png`) |
| `T_Valera_BaseColor.png`, `SK_Valera.fbx` | атлас 1024×1024 і меш зі скелетом (9 334 трикутники; слоти `M_Valera_Body`, `M_Valera_Face`, `M_Valera_Hair`) |
| `A_Valera_*.fbx` | 24 анімації (лише скелет, на місці, 30 fps) |

## Анімації (24 шт., 30 fps, без root motion)

| Анімація | Кадри | Коли грає (`AYosypClient`) |
|---|---|---|
| `A_Valera_Idle` | 120, цикл | міцна стійка, легенько підкидає молоток і поправляє жовту каску лівою рукою |
| `A_Valera_Talk` | 72, цикл | заводський торг: активно жестикулює лівою рукою, молоток ритмічно похитується |
| `A_Valera_Angry` | 48, цикл | розлютився: бойова стійка «бичком», молоток занесений високо, лівий кулак уперед |
| `A_Valera_Attack` | 30, раз | важкий удар молотком з-за плеча вперед-униз |
| `A_Valera_Hit` | 36, раз | отримав удар: голова відкидається назад, каска підстрибує й сідає назад |
| `A_Valera_Hopak` | 150, цикл | горілка з салом (`Shared/hopak_anims.py`): присядка-викид, тупцювання з молотком над головою, стрибок-розніжка |
| `A_Valera_RedEyes` | 180, раз | хрінівка (`Shared/khrin_anims.py`, 6 с): очі вирячуються й пульсують (`eye_l`/`eye_r`), притримує лоб/каску, сльози, «Апчхи!» (каска підлітає на `cap`) |
| `A_Valera_Woozy/SitDown/Sit/LieDown/Sleep/GetUp/Shuffle` | — | «синька» від самогону на лавці (`Shared/drunk_sleep_anims.py`) |
| `A_Valera_WallSitDown/WallSit/WallLieDown/WallSleep/WallGetUp` | — | «синька» біля стіни, якщо лавки немає |
| `A_Valera_Boil/FireBreath/PanicRun/Dunk/Walk` | — | перцівка (`Shared/fire_anims.py`): каска злітає на кістці `cap`, вуса обпалюються через `M_Valera_Hair` |

## Перебудова

```powershell
python gen_valera.py
sculta.cmd eval --strict --scene --out SK_Valera.glb Valera.sculta
sculta.cmd eval --strict --scene --out Valera_parts.glb Valera_parts.sculta
sculta.cmd eval --strict --scene --out SM_Valera_Hammer.glb --render SM_Valera_Hammer_preview.png --view quad Valera_Hammer.sculta
& "C:\Program Files\Blender Foundation\Blender 5.3\blender.exe" -b --python bake_rig_export_fbx.py -- SK_Valera.glb T_Valera_BaseColor.png SK_Valera.fbx
& "C:\Program Files\Blender Foundation\Blender 5.3\blender.exe" -b --python render_preview.py
& "C:\Program Files\Blender Foundation\Blender 5.3\blender.exe" -b --python render_anim_test.py
```

## Імпорт і підключення в UE5
- Скрипт імпорту: `scripts/import_valera_ue5.py` (запускати в закритому редакторі без `-AllowCommandletRendering` або через Tools → Execute Python Script).
- Рядок для `Config/DefaultGame.ini` (`[/Script/BetterCallYosyp.YosypArtSettings]`):

```ini
+Characters=(Key="Client.Valera",Mesh="/Game/Characters/Valera/SK_Valera.SK_Valera",HandProp="/Game/Characters/Valera/SM_Valera_Hammer.SM_Valera_Hammer",FaceSlot="M_Valera_Face",HairSlot="M_Valera_Hair",IdleAnim="/Game/Characters/Valera/A_Valera_Idle.A_Valera_Idle",TalkAnim="/Game/Characters/Valera/A_Valera_Talk.A_Valera_Talk",AngryAnim="/Game/Characters/Valera/A_Valera_Angry.A_Valera_Angry",AttackAnim="/Game/Characters/Valera/A_Valera_Attack.A_Valera_Attack",HitAnim="/Game/Characters/Valera/A_Valera_Hit.A_Valera_Hit",HopakAnim="/Game/Characters/Valera/A_Valera_Hopak.A_Valera_Hopak",RedEyesAnim="/Game/Characters/Valera/A_Valera_RedEyes.A_Valera_RedEyes",WoozyAnim="/Game/Characters/Valera/A_Valera_Woozy.A_Valera_Woozy",SitDownAnim="/Game/Characters/Valera/A_Valera_SitDown.A_Valera_SitDown",SitAnim="/Game/Characters/Valera/A_Valera_Sit.A_Valera_Sit",LieDownAnim="/Game/Characters/Valera/A_Valera_LieDown.A_Valera_LieDown",SleepAnim="/Game/Characters/Valera/A_Valera_Sleep.A_Valera_Sleep",GetUpAnim="/Game/Characters/Valera/A_Valera_GetUp.A_Valera_GetUp",ShuffleAnim="/Game/Characters/Valera/A_Valera_Shuffle.A_Valera_Shuffle",BoilAnim="/Game/Characters/Valera/A_Valera_Boil.A_Valera_Boil",FireBreathAnim="/Game/Characters/Valera/A_Valera_FireBreath.A_Valera_FireBreath",PanicRunAnim="/Game/Characters/Valera/A_Valera_PanicRun.A_Valera_PanicRun",DunkAnim="/Game/Characters/Valera/A_Valera_Dunk.A_Valera_Dunk",WalkAnim="/Game/Characters/Valera/A_Valera_Walk.A_Valera_Walk",WallSitDownAnim="/Game/Characters/Valera/A_Valera_WallSitDown.A_Valera_WallSitDown",WallSitAnim="/Game/Characters/Valera/A_Valera_WallSit.A_Valera_WallSit",WallLieDownAnim="/Game/Characters/Valera/A_Valera_WallLieDown.A_Valera_WallLieDown",WallSleepAnim="/Game/Characters/Valera/A_Valera_WallSleep.A_Valera_WallSleep",WallGetUpAnim="/Game/Characters/Valera/A_Valera_WallGetUp.A_Valera_WallGetUp")
```
