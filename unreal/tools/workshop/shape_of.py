# The shape of some skeletal meshes, as text, for fitting things to them in Blender (a belt round a waist, a badge on a chest): where each point is, the
# triangles, and where the bones are as it stands. For working on the game (dev.ps1 python -Script shape_of.py -More "-EnablePlugins=GeometryScripting").
# It only reads; what it writes goes into out/shapes next to dev.ps1 and stays on the PC it was made on (they are City Sample's meshes, not ours to share).
import os
import unreal

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, 'out', 'shapes')
M, F = '/Game/Crowd/Character/Male/NormalWeight/Meshes/', '/Game/Crowd/Character/Female/NormalWeight/Meshes/'
WANTED = [M + 'm_tal_nrw_buttonDown_tie', M + 'm_tal_nrw_slacks_belt', F + 'f_tal_nrw_buttonDown', F + 'f_tal_nrw_slacks', F + 'f_tal_nrw_slacks_belt']
if os.environ.get('SC_SHAPES'):
    WANTED = [w.strip() for w in os.environ['SC_SHAPES'].split(',') if w.strip()]


def one(path):
    mesh = unreal.load_asset(path)
    if not mesh:
        return 'not there'
    d = unreal.DynamicMesh()
    unreal.GeometryScript_AssetUtils.copy_mesh_from_skeletal_mesh(mesh, d, unreal.GeometryScriptCopyMeshFromAssetOptions(), unreal.GeometryScriptMeshReadLOD())
    got = unreal.GeometryScript_MeshQueries.get_all_vertex_positions(d, False)
    points = [x for x in (got if isinstance(got, tuple) else (got,)) if isinstance(x, unreal.GeometryScriptVectorList)][0]
    got = unreal.GeometryScript_MeshQueries.get_all_triangle_indices(d, False)
    tris = [x for x in (got if isinstance(got, tuple) else (got,)) if isinstance(x, unreal.GeometryScriptTriangleList)][0]
    v = unreal.GeometryScript_List.convert_vector_list_to_array(points)
    t = unreal.GeometryScript_List.convert_triangle_list_to_array(tris)
    got = unreal.GeometryScript_BoneWeights.get_all_bones_info(d)
    bones = [x for x in (got if isinstance(got, tuple) else (got,)) if isinstance(x, (unreal.Array, list))][0]
    os.makedirs(OUT, exist_ok=True)
    name = path.rsplit('/', 1)[1]
    with open(os.path.join(OUT, name + '.txt'), 'w', newline='\n') as f:
        for b in bones:
            w = b.world_transform
            p, q, s = w.translation, w.rotation, w.scale3d
            f.write('b %s %d %.3f %.3f %.3f %.5f %.5f %.5f %.5f %.3f\n' % (str(b.name), b.parent_index, p.x, p.y, p.z, q.x, q.y, q.z, q.w, s.x))
        for p in v:
            f.write('v %.2f %.2f %.2f\n' % (p.x, p.y, p.z))
        for k in t:
            f.write('t %d %d %d\n' % (k.x, k.y, k.z))
    return '%d points, %d triangles, %d bones' % (len(v), len(t), len(bones))


for w in WANTED:
    try:
        unreal.log('SHAPE %s: %s' % (w.rsplit('/', 1)[1], one(w)))
    except Exception as e:          # (say so and go on with the next)
        unreal.log_error('SHAPE %s: %r' % (w.rsplit('/', 1)[1], e))
