"""Imports Data/*.csv into Data Tables under /Game/Data.

CSV files are the source of truth: edit them, then run ./scripts/import-data.sh.
Existing tables are refilled from CSV, so edits made to them in the editor are overwritten.

DT_*.uasset are LFS-lockable, so git keeps them read-only until you `git lfs lock` them.
Read-only tables are skipped with a warning: lock the ones whose CSV you changed, then rerun.
"""
import os
import unreal

TABLES = (
    # CSV file, asset name, row struct
    ("Items.csv", "DT_Items", "/Script/BetterCallYosyp.YosypItemRow"),
    ("Balance.csv", "DT_Balance", "/Script/BetterCallYosyp.YosypBalanceRow"),
    ("Recipes.csv", "DT_Recipes", "/Script/BetterCallYosyp.YosypRecipeRow"),
    ("Clients.csv", "DT_Clients", "/Script/BetterCallYosyp.YosypClientRow"),
    ("Equipment.csv", "DT_Equipment", "/Script/BetterCallYosyp.YosypEquipmentRow"),
    ("Properties.csv", "DT_Properties", "/Script/BetterCallYosyp.YosypPropertyRow"),
    ("Goals.csv", "DT_Goals", "/Script/BetterCallYosyp.YosypGoalRow"),
)
DEST = "/Game/Data"

assets = unreal.get_editor_subsystem(unreal.EditorAssetSubsystem)
tools = unreal.AssetToolsHelpers.get_asset_tools()
project_dir = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
data_dir = os.path.join(project_dir, "Data")
content_dir = os.path.join(project_dir, "Content", "Data")


def fail(msg):
    unreal.log_error("import_data: " + msg)
    raise RuntimeError(msg)


for csv_name, asset_name, struct_path in TABLES:
    csv_path = os.path.join(data_dir, csv_name)
    if not os.path.isfile(csv_path):
        fail("missing " + csv_path)
    struct = unreal.load_object(None, struct_path)
    if not struct:
        fail("row struct %s not found; build the project first" % struct_path)

    asset_path = DEST + "/" + asset_name
    asset_file = os.path.join(content_dir, asset_name + ".uasset")
    if os.path.isfile(asset_file) and not os.access(asset_file, os.W_OK):
        unreal.log_warning("import_data: skipped %s: read-only (not locked). "
                           "If %s changed: git lfs lock Content/Data/%s.uasset" % (asset_path, csv_name, asset_name))
        continue
    if assets.does_asset_exist(asset_path):
        table = unreal.load_asset(asset_path)
    else:
        factory = unreal.DataTableFactory()
        factory.set_editor_property("struct", struct)
        table = tools.create_asset(asset_name, DEST, unreal.DataTable, factory)
    if not table:
        fail("cannot create " + asset_path)

    if not unreal.DataTableFunctionLibrary.fill_data_table_from_csv_file(table, csv_path, struct):
        fail("cannot import " + csv_path)
    if not assets.save_loaded_asset(table, only_if_is_dirty=False):
        fail("cannot save " + asset_path)
    rows = unreal.DataTableFunctionLibrary.get_data_table_row_names(table)
    unreal.log("import_data: %s <- %s (%d rows)" % (asset_path, csv_name, len(rows)))
