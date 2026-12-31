# What the city is built of: where every entrance, awning, sign and cash machine stands, and what the entrances themselves are made of.
# For working on the game (dev.ps1 python -Script look_city.py -More "-EnablePlugins=GeometryScripting"). It only reads: nothing is saved in the project.
import math
import os
import re
import time
import traceback

import unreal

OUT = 'C:/new unreal/dev/out/city'
os.makedirs(OUT, exist_ok=True)
T0 = time.time()
LOG = open(OUT + '/info.txt', 'w', encoding='utf-8')
WANT = re.compile(r'Entrance|Awning|_Sign|_ATM|Plaque|Storefront|Door|Canopy|Marquee', re.I)


def say(*a):
    s = '%5.0f ' % (time.time() - T0) + ' '.join(str(x) for x in a)
    LOG.write(s + '\n')
    LOG.flush()
    unreal.log('LOOKCITY ' + s[:300])


def part(f, *a):
    try:
        return f(*a)
    except Exception:
        say('FAILED', f.__name__, a[:1], traceback.format_exc())
        return None


def v(x):
    return '%.0f,%.0f,%.0f' % (x.x, x.y, x.z)


def guns():
    e = unreal.get_editor_subsystem(unreal.SkeletalMeshEditorSubsystem)
    for p in ('/Game/Weapons/Pistol/Mesh/SK_Pistol', '/Game/Weapons/Rifle/Mesh/SK_Rifle', '/Game/Weapons/Shotgun/Mesh/SKM_Shotgun'):
        m = unreal.load_asset(p)
        say('GUN', p, m is not None)
        if not m:
            continue

        def lods():
            n = e.get_lod_count(m)
            say('  levels', n, [e.get_num_verts(m, i) for i in range(n)])

        def box():
            b = m.get_bounds()
            say('  box middle', v(b.origin), 'half', v(b.box_extent))

        def paint():
            for i, s in enumerate(m.get_editor_property('materials')):
                mi = s.get_editor_property('material_interface')
                say('  material', i, s.get_editor_property('material_slot_name'), mi.get_path_name() if mi else None)
                if mi:
                    for n in unreal.MaterialEditingLibrary.get_texture_parameter_names(mi):
                        t = None
                        try:
                            t = unreal.MaterialEditingLibrary.get_material_instance_texture_parameter_value(mi, n)
                        except Exception:
                            pass
                        say('      ', n, t.get_path_name() if t else None, t.get_editor_property('compression_settings') if t else '')

        def sockets():
            for i in range(m.num_sockets()):
                k = m.get_socket_by_index(i)
                say('  socket', k.get_editor_property('socket_name'), k.get_editor_property('bone_name'), v(k.get_editor_property('relative_location')),
                    k.get_editor_property('relative_rotation'))

        def bones():
            pose = m.get_editor_property('skeleton').get_reference_pose()
            for b in pose.get_bone_names():
                t = pose.get_bone_pose(b, unreal.AnimPoseSpaces.WORLD)
                say('  bone', b, v(t.translation), t.rotation.rotator())
        for f in (lods, box, paint, sockets, bones):
            part(f)


LIB = unreal.WorldPartitionBlueprintLibrary


def find():
    unreal.EditorLoadingAndSavingUtils.load_map('/Game/Map/Small_City_LVL')
    d = list(LIB.get_actor_descs() or [])
    say('actors', len(d))
    count, one = {}, {}
    for x in d:
        k = str(x.native_class.get_name() if hasattr(x.native_class, 'get_name') else x.native_class)
        count[k] = count.get(k, 0) + 1
        one.setdefault(k, []).append(x)
    for k in sorted(count, key=lambda k: -count[k]):
        say('KIND', k, count[k])
        for x in one[k][:: max(1, len(one[k]) // 6)][:6]:
            say('     ', x.label, '|', x.folder_path, '|', x.runtime_grid, '|', v(x.bounds.min), v(x.bounds.max), '|', x.is_spatially_loaded, x.actor_is_editor_only)
    return d


def load(d):
    """every actor, some at a time: the parts wanted written out, the rest only counted"""
    use = [x for x in d if not x.actor_is_editor_only]
    use.sort(key=lambda x: (math.floor((x.bounds.min.x + x.bounds.max.x) / 40000.0), math.floor((x.bounds.min.y + x.bounds.max.y) / 40000.0)))
    book = open(OUT + '/parts.txt', 'w', encoding='utf-8')
    kinds, paths, paints = {}, {}, {}
    level = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    step, found = 400, 0
    before = set(a.get_path_name() for a in level.get_all_level_actors())
    for at in range(0, len(use), step):
        some = [x.guid for x in use[at:at + step]]
        LIB.load_actors(some)
        n = 0
        for a in level.get_all_level_actors():
            if a.get_path_name() in before:
                continue
            n += 1
            for c in a.get_components_by_class(unreal.StaticMeshComponent):
                m = c.get_editor_property('static_mesh')
                if not m:
                    continue
                name = m.get_name()
                many = isinstance(c, unreal.InstancedStaticMeshComponent)
                k = c.get_instance_count() if many else 1
                kinds[name] = kinds.get(name, 0) + k
                paths[name] = m.get_path_name()
                if not WANT.search(name):
                    continue
                mats = ';'.join(x.get_name() if x else '-' for x in c.get_materials())
                for i in range(k):
                    t = c.get_instance_transform(i, True) if many else c.get_world_transform()
                    if not t:
                        continue
                    r = t.rotation.rotator()
                    found += 1
                    if mats not in paints:
                        paints[mats] = len(paints)
                    book.write('%s|%.1f|%.1f|%.1f|%.2f|%.2f|%.3f|%.3f|%.3f|%s|%d\n' % (
                        name, t.translation.x, t.translation.y, t.translation.z, r.yaw, r.pitch, t.scale3d.x, t.scale3d.y, t.scale3d.z, a.get_actor_label(), paints[mats]))
        LIB.unload_actors(some)
        unreal.SystemLibrary.collect_garbage()
        book.flush()
        say('loaded', at + len(some), 'of', len(use), ':', n, 'actors,', found, 'parts so far')
    book.close()
    with open(OUT + '/paints.txt', 'w', encoding='utf-8') as f:
        for k, i in sorted(paints.items(), key=lambda t: t[1]):
            f.write('%d|%s\n' % (i, k))
    with open(OUT + '/meshes.txt', 'w', encoding='utf-8') as f:
        for k in sorted(kinds):
            f.write('%s|%d|%s\n' % (k, kinds[k], paths[k]))
    say('kinds of part', len(kinds), 'wanted', found)
    return kinds, paths


def shape(name, path, out):
    m = unreal.load_asset(path)
    b = m.get_bounding_box()
    out.write('MESH %s|%s|%s\n' % (name, v(b.min), v(b.max)))
    slots = []
    for s in m.get_editor_property('static_materials'):
        mi = s.get_editor_property('material_interface')
        slots.append(mi.get_name() if mi else '-')
    out.write('  paints ' + ' ; '.join(slots) + '\n')
    d = unreal.DynamicMesh()
    unreal.GeometryScript_AssetUtils.copy_mesh_from_static_mesh(m, d, unreal.GeometryScriptCopyMeshFromAssetOptions(), unreal.GeometryScriptMeshReadLOD())
    whole = d.get_triangle_count()
    pool = unreal.DynamicMeshPool()
    got = unreal.GeometryScript_MeshDecomposition.split_mesh_by_components(d, pool)
    parts = got[-1] if isinstance(got, tuple) else got
    if not isinstance(parts, (list, unreal.Array)):
        out.write('  ? %r\n' % (got,))
        return
    rows = []
    for p in parts:
        q = unreal.GeometryScript_MeshQueries.get_mesh_bounding_box(p)
        size = (q.max.x - q.min.x, q.max.y - q.min.y, q.max.z - q.min.z)
        if q.min.z > 120 or size[2] < 120:
            continue
        ids = {}
        try:
            got2 = unreal.GeometryScript_Materials.get_all_triangle_material_ids(p)
            lst = got2[0] if isinstance(got2, tuple) else got2
            for i in list(unreal.GeometryScript_List.convert_index_list_to_array(lst))[:4000]:
                ids[i] = ids.get(i, 0) + 1
        except Exception:
            pass
        rows.append((size[0] * size[2], '  part %s %s tris %d paints %s\n' % (v(q.min), v(q.max), p.get_triangle_count(),
                     ','.join(slots[i] if i < len(slots) else str(i) for i in sorted(ids, key=lambda i: -ids[i])[:4]))))
    rows.sort(key=lambda r: -r[0])
    out.write('  triangles %d in %d parts, %d tall ones from the ground\n' % (whole, len(parts), len(rows)))
    for r in rows[:70]:
        out.write(r[1])
    out.flush()


def shapes(kinds, paths):
    say('geometry tools', hasattr(unreal, 'GeometryScript_AssetUtils'), hasattr(unreal, 'GeometryScript_MeshDecomposition'), hasattr(unreal, 'GeometryScript_List'))
    if hasattr(unreal, 'GeometryScript_AssetUtils'):
        for k in ('copy_mesh_from_static_mesh', 'copy_mesh_from_static_mesh_v2'):
            f = getattr(unreal.GeometryScript_AssetUtils, k, None)
            say(k, (f.__doc__ or '')[:900] if f else None)
        say('split', (unreal.GeometryScript_MeshDecomposition.split_mesh_by_components.__doc__ or '')[:900])
    with open(OUT + '/entrances.txt', 'w', encoding='utf-8') as out:
        names = [k for k in sorted(kinds) if re.search(r'Entrance', k) and not re.search(r'decal|_L0?[2-9]|_L301', k, re.I)]
        say('entrances', len(names))
        for i, k in enumerate(names):
            try:
                shape(k, paths[k], out)
            except Exception:
                out.write('  FAILED ' + traceback.format_exc().replace('\n', ' / ')[-700:] + '\n')
            if i % 10 == 9:
                say('  shapes', i + 1)
                unreal.SystemLibrary.collect_garbage()


part(guns)
ds = part(find)
if ds:
    got = part(load, ds)
    if got:
        part(shapes, *got)
say('END')
LOG.close()
