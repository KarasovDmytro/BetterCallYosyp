"""Ставить на L_Prototype моделі ринку, зупинки, лавки біля неї й халупи Йосипа замість кубиків із build_district_map.py.

Що ставиться (моделі — Art/Models/<Name>/<Name>.sculta, імпорт: ./scripts/import-models.sh):
  * ринок, стиль «Ярмарок»: ятки MarketStall / MarketStallParaska, тин MarketFence навколо, тачка з кавунами,
    стоси ящиків із котом і голубами, лавка зі смітником; плита ринку — витоптаний ґрунт (MI_YosypRoadside);
  * зупинка, стиль «Хатинка»: павільйон BusStop, стовп із табличкою «A» й розкладом, бідони, велосипед, пес;
  * лавка біля зупинки, стиль «Колода»: StopBench;
  * халупа Йосипа, стиль «Мазанка» (занедбана): Shack — стіни, стріха, кімната з меблями, двір. Ліжко, чан і апарат
    лишаються ігровими акторами (Shack_Bed, Shack_Fermenter, Shack_Still); стіни моделі збігаються з колізією Shack_Wall*;
  * магазин пляшок, стиль «Наливайка»: ShopBottles — цегляна хата, смугаста маркіза, вітрини з пляшками, бочка квасу.

Кубики, які моделі заміняють, не видаляються: їх лише ховає (set_visibility(False)), а колізія лишається.
По ній ходять гравець і клієнти, а дід Михайло після самогону знаходить лавку (AYosypClient::FindBench шукає поверхню
30–70 см позаду себе: сидіння StopBench — рівно 45 см над кубиком «Bench» 200×50×45).
Тому самі моделі — без колізії, крім невеликих предметів на площі ринку (тачка, ящики, лавка).

Мітки починаються з "Dressing_" — build_district_map.py їх не чіпає. Але якщо його перезапустити, кубики знову стануть
видимими: тоді перезапусти й цей скрипт (повторний запуск ставить усе на ті самі місця).

Пише Content/Maps/L_Prototype.umap: спершу git lfs lock, редактор закритий:
  ./scripts/run-editor-python.sh scripts/place_dressing.py
"""
import unreal

MAP = "/Game/Maps/L_Prototype"
PREFIX = "Dressing_"
PAD_MATERIAL = "/Game/Materials/Ground/MI_YosypRoadside"

# Моделі дивляться «лицем» по +X; yaw 90 — лицем на північ (+Y), -90 — на південь, 0 — на схід, 180 — на захід.
# (мітка, модель, x, y, yaw, колізія)
MARKET = [
    ("Market_StallParaska", "MarketStallParaska", -1900.0, 2400.0, -90.0, False),
    ("Market_StallWest", "MarketStall", -2550.0, 2400.0, -90.0, False),
    ("Market_StallEast", "MarketStall", -1250.0, 2400.0, -90.0, False),
    ("Market_Cart", "MarketCart", -2250.0, 1750.0, 30.0, True),
    ("Market_CratesWest", "MarketCrateStack", -2950.0, 2000.0, 90.0, True),
    ("Market_CratesEast", "MarketCrateStack", -950.0, 2700.0, -150.0, True),
    ("Market_Bench", "MarketBench", -820.0, 1900.0, 180.0, True),
]
MARKET += [("Market_FenceNorth_%d" % (i + 1), "MarketFence", -2950.0 + 300.0 * i, 3100.0, -90.0, False) for i in range(8)]
MARKET += [("Market_FenceWest_%d" % (i + 1), "MarketFence", -3100.0, 1450.0 + 300.0 * i, 0.0, False) for i in range(6)]
MARKET += [("Market_FenceEast_%d" % (i + 1), "MarketFence", -700.0, 1450.0 + 300.0 * i, 180.0, False) for i in range(6)]
STOP = [
    ("BusStop", "BusStop", -3650.0, -1950.0, 90.0, False),
    ("BusStop_Sign", "BusStopSign", -3410.0, -1620.0, 90.0, False),
    ("BusStop_Props", "BusStopProps", -4120.0, -1780.0, 80.0, False),
    ("BusStop_Bench", "StopBench", -3250.0, -1900.0, 90.0, False),
]
SHACK = [
    ("Shack", "Shack", 1000.0, 0.0, 0.0, False),
]
# Магазин пляшок («Магазин розхідників»), стиль «Наливайка». З колізією моделі: бочка квасу, столики й стовпчики
# маркізи тверді; прилавок і стіни дублюють сховані кубики, ігрова пляшка Shop_Consumables_EmptyBottle лишається на прилавку.
SHOP = [
    ("Shop_Bottles", "ShopBottles", -2400.0, -150.0, -90.0, True),
]

# Кубики, що ховаються (колізія лишається): точна мітка або початок мітки.
HIDE_EXACT = ("Market_Counter", "Market_Canopy", "Bench", "Shack_Roof", "Shop_Consumables_Counter", "Shop_Consumables_Canopy")
HIDE_PREFIX = ("District_Market_Post_", "District_Market_StallWest", "District_Market_StallEast", "District_Market_Fence",
               "District_MktFencePost", "District_BusStop_", "Shack_Wall", "District_Shack_",
               "District_ShopConsumables_", "District_ShopCons_")

actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)


def disable_collision(actor, comp):
    comp.set_collision_profile_name("NoCollision")
    comp.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
    comp.set_editor_property("can_ever_affect_navigation", False)
    actor.set_actor_enable_collision(False)


def place(label, model, x, y, yaw, collision):
    mesh = unreal.load_asset("/Game/Models/%s/SM_%s" % (model, model))
    if not mesh:
        raise RuntimeError("no /Game/Models/%s (./scripts/import-models.sh %s)" % (model, model))
    actor = actors.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(x, y, 0.0), unreal.Rotator(roll=0.0, pitch=0.0, yaw=yaw))
    actor.set_actor_label(PREFIX + label)
    actor.set_folder_path("Dressing/" + label.split("_")[0])
    comp = actor.static_mesh_component
    comp.set_static_mesh(mesh)
    if not collision:
        disable_collision(actor, comp)


def place_hidden_floor(label, x, y, z, sx_cm, sy_cm, sz_cm, folder="Dressing/BusStop"):
    actor = actors.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(x, y, z), unreal.Rotator())
    actor.set_actor_label(PREFIX + label)
    actor.set_folder_path(folder)
    actor.set_actor_scale3d(unreal.Vector(sx_cm / 100.0, sy_cm / 100.0, sz_cm / 100.0))
    comp = actor.static_mesh_component
    comp.set_static_mesh(unreal.load_asset("/Engine/BasicShapes/Cube"))
    comp.set_visibility(False)
    comp.set_collision_enabled(unreal.CollisionEnabled.QUERY_AND_PHYSICS)


def main():
    level = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    if not level.load_level(MAP):
        raise RuntimeError("cannot load " + MAP)
    for actor in actors.get_all_level_actors():
        if actor.get_actor_label().startswith(PREFIX):
            actors.destroy_actor(actor)

    hidden = 0
    pad = None
    for actor in actors.get_all_level_actors():
        label = actor.get_actor_label()
        if label == "District_Market_Pad":
            pad = actor
        if label in HIDE_EXACT or label.startswith(HIDE_PREFIX):
            for comp in actor.get_components_by_class(unreal.PrimitiveComponent):
                comp.set_visibility(False)
            hidden += 1
    if pad is None:
        raise RuntimeError("District_Market_Pad not found")
    pad.static_mesh_component.set_material(0, unreal.load_asset(PAD_MATERIAL))

    for spec in MARKET + STOP + SHACK + SHOP:
        place(*spec)
    # 8-см плита підлоги зупинки: Степан перечіплюється через неї (AYosypClient::FindTripLedge), бо сам SM_BusStop без колізії.
    place_hidden_floor("BusStop_Floor", -3650.0, -1945.0, 4.0, 430.0, 220.0, 8.0)

    # Як і place_water_wells.py: недобудований NavMesh не зберігаємо, гра збудує його сама.
    for actor in actors.get_all_level_actors():
        if isinstance(actor, unreal.RecastNavMesh):
            actors.destroy_actor(actor)
    if not level.save_current_level():
        raise RuntimeError("save_current_level failed (git lfs lock Content/Maps/L_Prototype.umap?)")
    unreal.log("place_dressing: placed %d models, hid %d greybox actors" % (len(MARKET) + len(STOP) + len(SHACK) + len(SHOP), hidden))


if __name__ == "__main__":
    main()
