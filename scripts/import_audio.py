"""Imports Art/Audio/*.wav into /Game/Audio/ and creates USoundAttenuation assets.

Run headless (editor must be closed):
  UnrealEditor-Cmd.exe BetterCallYosyp.uproject -run=pythonscript -script=scripts/import_audio.py -unattended -nosplash -nullrhi -stdout -FullStdOutLogOutput
"""
import glob
import os
import unreal

REPO_ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC_DIR = os.path.join(REPO_ROOT, "Art", "Audio")
DEST_PATH = "/Game/Audio"
CONTENT_AUDIO_DIR = os.path.join(REPO_ROOT, "Content", "Audio")

assets = unreal.get_editor_subsystem(unreal.EditorAssetSubsystem)
asset_tools = unreal.AssetToolsHelpers.get_asset_tools()


def fail(msg):
    unreal.log_error("import_audio: " + msg)
    raise RuntimeError(msg)


def is_readonly_uasset(stem):
    uasset = os.path.join(CONTENT_AUDIO_DIR, stem + ".uasset")
    return os.path.exists(uasset) and not os.access(uasset, os.W_OK)


def import_wavs():
    wavs = sorted(glob.glob(os.path.join(SRC_DIR, "*.wav")))
    if not wavs:
        fail("no wav files in " + SRC_DIR)

    tasks = []
    imported_stems = []
    for wav in wavs:
        stem = os.path.splitext(os.path.basename(wav))[0]
        imported_stems.append(stem)
        if is_readonly_uasset(stem):
            unreal.log("import_audio: skipping read-only existing asset " + stem)
            continue
        task = unreal.AssetImportTask()
        task.filename = wav
        task.destination_path = DEST_PATH
        task.destination_name = stem
        task.replace_existing = True
        task.automated = True
        task.save = True
        tasks.append(task)

    if tasks:
        asset_tools.import_asset_tasks(tasks)

    loop_count = 0
    for stem in imported_stems:
        asset_path = "%s/%s" % (DEST_PATH, stem)
        sw = unreal.load_asset(asset_path)
        if not sw:
            fail("failed to load imported SoundWave " + asset_path)
        if stem.startswith("AMB_"):
            if not is_readonly_uasset(stem):
                sw.set_editor_property("looping", True)
                assets.save_asset(asset_path, only_if_is_dirty=False)
            loop_count += 1
        elif stem.startswith("MUS_") and not is_readonly_uasset(stem):
            # Пісні радіо (клуб, ринок) грають один раз (радіо саме перемикає їх по колу) і не перезапускаються з початку,
            # коли їх тимчасово не чути.
            sw.set_editor_property("looping", False)
            sw.set_editor_property("virtualization_mode", unreal.VirtualizationMode.PLAY_WHEN_SILENT)
            assets.save_asset(asset_path, only_if_is_dirty=False)
    return len(imported_stems), loop_count


def create_attenuations():
    specs = (
        ("SA_Equipment", 160.0, 750.0),
        ("SA_Police", 300.0, 2200.0),
        ("SA_AmbientZone", 700.0, 2400.0),
        ("SA_VillageWide", 2500.0, 7500.0),
    )
    created = 0
    for name, inner_radius, falloff in specs:
        asset_path = "%s/%s" % (DEST_PATH, name)
        if is_readonly_uasset(name):
            created += 1
            continue
        sa = unreal.load_asset(asset_path)
        if not sa:
            sa = asset_tools.create_asset(
                name, DEST_PATH, unreal.SoundAttenuation, unreal.SoundAttenuationFactory()
            )
        if not sa:
            fail("cannot create SoundAttenuation " + asset_path)

        settings = sa.get_editor_property("attenuation")
        settings.set_editor_property("spatialize", True)
        settings.set_editor_property("attenuation_shape", unreal.AttenuationShape.SPHERE)
        settings.set_editor_property("attenuation_shape_extents", unreal.Vector(inner_radius, 0.0, 0.0))
        settings.set_editor_property("falloff_distance", falloff)
        sa.set_editor_property("attenuation", settings)
        assets.save_asset(asset_path, only_if_is_dirty=False)
        created += 1
    return created


MIX_PATH = "/Game/Audio/Mix"
SOUND_CLASSES = ("SC_YosypMusic", "SC_YosypSfx", "SC_YosypAmbience", "SC_YosypVoice")
VOLUME_MIX = "SM_YosypVolume"


def create_sound_classes():
    """Classes of the volume channels (music / sounds / ambience) and the mix the pause-menu sliders drive.

    The game sets each sound's class on its audio component (UYosypVolumeSubsystem), so the sound waves stay untouched.
    """
    created = 0
    for name, cls, factory in [(n, unreal.SoundClass, unreal.SoundClassFactory) for n in SOUND_CLASSES] + [
            (VOLUME_MIX, unreal.SoundMix, unreal.SoundMixFactory)]:
        path = "%s/%s" % (MIX_PATH, name)
        if assets.does_asset_exist(path):
            continue
        if not asset_tools.create_asset(name, MIX_PATH, cls, factory()):
            fail("cannot create " + path)
        assets.save_asset(path, only_if_is_dirty=False)
        created += 1
    return created


def main():
    imported, loops = import_wavs()
    attens = create_attenuations()
    create_sound_classes()
    unreal.log("import_audio: imported=%d loops=%d attenuations=%d" % (imported, loops, attens))


if __name__ == "__main__":
    main()
