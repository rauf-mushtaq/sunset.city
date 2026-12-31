"""Makes the game's people with Epic's MetaHuman Creator, from a script, in the workshop project (never in the game's).

    UnrealEditor.exe Packs.uproject -ExecutePythonScript="<folder>/make_people.py"

It does what `people.txt` beside it says (or the file SC_PEOPLE names) and writes `out/people.txt` there. One person a line (# is a remark):

    name | preset | body | quality | hair=<WI name>,beard=...,brows=...,melanin=0.97,redness=0.1 | outfit

  name     what they are called in the game's folders (/Game/MetaHumans/<name>)
  preset   whose face it starts from (/MetaHumanCharacter/Optional/Presets)
  body     one of the eighteen fixed bodies ("m_tal_nrw": the ones City Sample's clothes fit), or "own"
  quality  cinematic | high | medium | low
  melanin, redness   how dark and how red all of their hair is (0 to 1); without them it stays as the preset has it
  socks    yes or no: dark socks, painted on the skin (without it: men yes, women no)
A line with only a name and a preset, or the word "signin" by itself, does no more than ask for a rig: that is what brings up Epic's own sign-in page in
the PC's browser, once.

Each step that is done is kept in the workshop's own copy (/Game/Workshop/<name>), so a run that is stopped goes on where it was; somebody who is already
put together is only finished off (the skin under the clothes drawn in, the hair's colour). To make somebody again, write "again" behind the quality. It
stops by itself while there is still room on the disk (SC_ROOM, GB). The report has a line for each step, and ends with "END".

The editor keeps hold of some gigabytes for everybody it makes, and runs out of memory after five or so: SC_MOST=3 makes three and ends with "MORE", and
"dev.ps1 batch" with a line "people" starts it again until there is nobody left (SC_GOES_ON=1: the report goes on where it was). Who is done, and how
often somebody was tried (twice at most), is kept beside the report, in people-done.json.
"""
import json
import os
import shutil
import time
import traceback

import unreal

ROOT = "/Game/Workshop/"
PRESETS = "/MetaHumanCharacter/Optional/Presets/"
WARDROBE = "/MetaHumanCharacter/Optional/Grooms/Bindings/"
OUT = "/Game/MetaHumans"
ROOM = float(os.environ.get("SC_ROOM", "18"))
MOST = int(os.environ.get("SC_MOST", "0"))                # (0: everybody in one go)
FIT = 2                                                   # (how finish() fits them to the clothes: a higher number does everybody again)
WOOL = (0.012, 0.0125, 0.015, 1.0)
SLOTS = {"hair": "Hair", "brows": "Eyebrows", "beard": "Beard", "mustache": "Mustache", "lashes": "Eyelashes", "fuzz": "Peachfuzz"}

lib = unreal.EditorAssetLibrary
sub = unreal.get_editor_subsystem(unreal.MetaHumanCharacterEditorSubsystem)
report = None


def say(text):
    line = "%s %s" % (time.strftime("%H:%M:%S"), text)
    unreal.log("WORKSHOP " + line)
    if report:
        report.write(line + "\n")
        report.flush()


def state(c):
    try:
        return str(unreal.SunsetWorkshopLibrary.state_of(c))
    except Exception:                                    # (the workshop plugin is not built)
        return "%s (no workshop plugin)" % c.get_name()


def wardrobe(name):
    """The wardrobe item called WI_<name>, wherever it is kept."""
    want = name if name.startswith("WI_") else "WI_" + name
    for path in lib.list_assets("/MetaHumanCharacter/Optional", recursive=True, include_folder=False):
        if path.split("/")[-1].split(".")[0].lower() == want.lower():
            return unreal.load_asset(path)
    return None


def put_on(c, slot, name):
    item = wardrobe(name)
    if not item:
        say("  there is no %s" % name)
        return
    key = c.internal_collection.try_add_item_from_wardrobe_item(slot, item)
    ok = c.internal_collection.default_instance.try_add_slot_selection(unreal.MetaHumanPipelineSlotSelection(slot_name=slot, selected_item=key))
    say("  %s: %s (%s)" % (slot, name, ok))


def room():
    """GB free where the workshop is."""
    return shutil.disk_usage(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())).free / 1e9


def finish(name, melanin, redness, socks=False):
    """What City Sample's clothes need, and the hair's colour: once somebody is put together."""
    body = "%s/%s/Body/SKM_%s_BodyMesh" % (OUT, name, name)
    mesh = unreal.load_asset(body)
    if not mesh:
        say("  there is no %s" % body)
    elif lib.get_metadata_tag(mesh, "SunsetTucked"):
        say("  tucked in before")
    else:
        t = time.time()
        said = unreal.SunsetWorkshopLibrary.tuck_body(mesh)
        say("  %s (%.0f s)" % (said, time.time() - t))
        if said.startswith("tucked in"):
            lib.set_metadata_tag(mesh, "SunsetTucked", "1")
            lib.save_loaded_asset(mesh, only_if_is_dirty=False)
    if mesh and not lib.get_metadata_tag(mesh, "SunsetFeet"):
        said = unreal.SunsetWorkshopLibrary.tuck_feet(mesh)
        say("  " + said)
        if said.startswith("the feet"):
            lib.set_metadata_tag(mesh, "SunsetFeet", "1")
            lib.save_loaded_asset(mesh, only_if_is_dirty=False)
    skin = unreal.load_asset("%s/%s/Body/Baked/T_Body_BC" % (OUT, name))
    if mesh and skin and socks and not lib.get_metadata_tag(skin, "SunsetSocks"):
        shine = unreal.load_asset("%s/%s/Body/Baked/T_Body_SRMF" % (OUT, name))
        said = unreal.SunsetWorkshopLibrary.paint_socks(mesh, skin, shine, unreal.LinearColor(*WOOL), 15.0)
        say("  " + said)
        if said.startswith("socks"):
            lib.set_metadata_tag(skin, "SunsetSocks", "1")
            for each in (skin, shine):
                if each:
                    lib.save_loaded_asset(each, only_if_is_dirty=False)
    mel = unreal.MaterialEditingLibrary
    for path in lib.list_assets("%s/%s/Grooms" % (OUT, name), recursive=True, include_folder=False):
        made = unreal.load_asset(path)
        if not isinstance(made, unreal.MaterialInstanceConstant):
            continue
        was, changed = [], False
        for what, want in (("hairMelanin", melanin), ("hairRedness", redness)):
            now = mel.get_material_instance_scalar_parameter_value(made, what)
            was.append("%s %.2f" % (what, now))
            if want is not None and abs(now - want) > 0.004:
                changed |= bool(mel.set_material_instance_scalar_parameter_value(made, what, want))
                was[-1] += " -> %.2f" % mel.get_material_instance_scalar_parameter_value(made, what)
        say("  %s: %s" % (path.split(".")[-1], ", ".join(was)))
        if changed:
            mel.update_material_instance(made)
            lib.save_loaded_asset(made, only_if_is_dirty=False)


def one(name, preset, body, quality, wears, outfit):
    path = ROOT + name
    if not lib.does_asset_exist(path):
        c = lib.duplicate_asset(PRESETS + "%s.%s" % (preset, preset), path)
        if not c:
            say("%s: the preset %s is not there" % (name, preset))
            return False
        lib.save_asset(path)
    c = unreal.load_asset(path)
    say("%s: from %s" % (name, preset))
    for slot, what in wears.items():
        put_on(c, SLOTS.get(slot, slot), what)
    if outfit:
        put_on(c, "Outfits", outfit)
    if not sub.try_add_object_to_edit(c):
        say("  it cannot be opened")
        return False
    try:
        before = state(c)
        say("  " + before)
        if body and body != "own" and ("body " + body) not in before:
            say("  body %s: %s" % (body, unreal.SunsetWorkshopLibrary.set_fixed_body(c, body)))
        if "rig rigged" not in state(c):
            p = unreal.MetaHumanCharacterAutoRiggingRequestParams()
            p.blocking = True
            p.report_progress = False
            p.rig_type = unreal.MetaHumanRigType.JOINTS_AND_BLENDSHAPES if quality == "cinematic" else unreal.MetaHumanRigType.JOINTS_ONLY
            say("  asking for its rig")
            t = time.time()
            sub.request_auto_rigging(c, p)
            say("  the rig took %.0f s: %s" % (time.time() - t, state(c)))
            lib.save_asset(path)
        if quality == "signin":
            return True
        if "fine textures 1" not in state(c):
            p = unreal.MetaHumanCharacterTextureRequestParams()
            p.blocking = True
            p.report_progress = False
            say("  asking for its skin")
            t = time.time()
            sub.request_texture_sources(c, p)
            say("  the skin took %.0f s: %s" % (time.time() - t, state(c)))
            lib.save_asset(path)
        if not sub.can_build_meta_human(c, True):
            say("  it cannot be put together yet")
            return False
        p = unreal.MetaHumanCharacterEditorBuildParameters()
        p.pipeline_type = unreal.MetaHumanDefaultPipelineType.CINEMATIC if quality == "cinematic" else unreal.MetaHumanDefaultPipelineType.OPTIMIZED
        p.pipeline_quality = {"cinematic": unreal.MetaHumanQualityLevel.CINEMATIC, "high": unreal.MetaHumanQualityLevel.HIGH,
                              "medium": unreal.MetaHumanQualityLevel.MEDIUM, "low": unreal.MetaHumanQualityLevel.LOW}[quality]
        p.absolute_build_path = OUT
        p.common_folder_path = OUT + "/Common"
        p.name_override = name
        p.enable_wardrobe_item_validation = False
        t = time.time()
        try:
            sub.build_meta_human(character=c, params=p)
        except RuntimeError as e:                        # (an editor's message raised as an error: everything can still be there)
            say("  while putting together: %s" % str(e).replace("\n", " ")[:300])
            if not lib.does_asset_exist("%s/%s/BP_%s" % (OUT, name, name)):
                raise
        lib.save_directory(OUT, only_if_is_dirty=True, recursive=True)
        lib.save_asset(path)
        say("  put together in %.0f s" % (time.time() - t))
        return True
    finally:
        if sub.is_object_added_for_editing(c):
            sub.remove_object_to_edit(c)


def main():
    global report
    try:
        here = os.path.dirname(os.path.abspath(__file__))
    except NameError:
        here = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(unreal.Paths.convert_relative_path_to_full(unreal.Paths.get_project_file_path())))), "dev")
    people = os.environ.get("SC_PEOPLE") or os.path.join(here, "people.txt")
    to = os.path.join(here, "out", "people.txt")
    os.makedirs(os.path.dirname(to), exist_ok=True)
    report = open(to, "a" if os.environ.get("SC_GOES_ON") else "w", encoding="utf-8")
    kept = os.path.join(os.path.dirname(to), "people-done.json")
    try:
        book = json.load(open(kept, encoding="utf-8"))
    except Exception:
        book = {}

    def keep():
        with open(kept, "w", encoding="utf-8") as f:
            json.dump(book, f, indent=1)

    made, more = 0, False
    try:
        for line in open(people, encoding="utf-8"):
            line = line.split("#")[0].strip()
            if not line:
                continue
            if line == "signin":
                line = "SignIn | Trey | own | signin"
            f = [x.strip() for x in line.split("|")] + [""] * 6
            wears = dict(x.split("=", 1) for x in f[4].replace(" ", "").split(",") if "=" in x)
            melanin, redness = (float(wears.pop(x)) if x in wears else None for x in ("melanin", "redness"))
            socks = wears.pop("socks", "yes" if f[2].startswith("m_") else "no") == "yes"
            quality, again = (f[3] or "signin").split()[0], f[3].endswith("again")
            left = room()
            there = lib.does_asset_exist("%s/%s/BP_%s" % (OUT, f[0], f[0]))
            mine = book.setdefault(f[0], {"tries": 0, "done": False, "again": False})
            wants = [melanin, redness, FIT, socks]
            if there and mine["done"] and mine.get("hair") == wants and (mine["again"] or not again):
                continue                                 # (done, in this run or an earlier one)
            if left < ROOM:
                say("%s: not made, only %.0f GB are free" % (f[0], left))
                continue
            try:
                if there and not (again and not mine["again"]):
                    say("%s: put together before" % f[0])
                else:
                    if mine["tries"] >= 2:
                        say("%s: tried twice, left out" % f[0])
                        continue
                    if MOST and made >= MOST:
                        more = True
                        break
                    made += 1
                    mine["tries"] += 1
                    keep()
                    if not one(f[0], f[1], f[2], quality, wears, f[5]):
                        continue
                    mine["again"] = again
                if quality != "signin":
                    finish(f[0], melanin, redness, socks)
                    mine.update(done=True, hair=wants, tries=0)
                    keep()
            except Exception:
                say("%s: %s" % (f[0], traceback.format_exc()))
            say("  %.1f GB free" % room())
            unreal.SystemLibrary.collect_garbage()
    finally:
        say("MORE" if more else "END")
        report.close()
        unreal.SystemLibrary.quit_editor()


main()
