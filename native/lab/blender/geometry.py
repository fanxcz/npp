"""Export an evaluated Blender scene for the offline WebGL inspector."""
import base64
import gzip
import os
from pathlib import Path
import struct
import bpy


def export(key):
    root = Path(__file__).resolve().parents[1]/'geometry'
    root.mkdir(exist_ok=True)
    graph = bpy.context.evaluated_depsgraph_get()
    vertices = bytearray()
    indices = bytearray()
    # One vertex per polygon corner keeps flat surfaces and sharp edges.
    for obj in bpy.context.scene.objects:
        if obj.type not in ('MESH', 'FONT'):
            continue
        evaluated = obj.evaluated_get(graph)
        mesh = evaluated.to_mesh()
        mesh.calc_loop_triangles()
        matrix = obj.matrix_world
        rotation = matrix.to_3x3().inverted().transposed()
        rgb = bytes.fromhex(obj.active_material.name[:6])
        lookup = {}
        for tri in mesh.loop_triangles:
            normal = (rotation @ tri.normal).normalized()
            for idx in tri.vertices:
                pos = matrix @ mesh.vertices[idx].co
                data = struct.pack('<3h3b3s', *[round(v*1000) for v in pos],
                                   *[round(v*127) for v in normal], rgb)
                if data not in lookup:
                    lookup[data] = len(vertices)//12
                    vertices.extend(data)
                indices.extend(struct.pack('<I',lookup[data]))
        evaluated.to_mesh_clear()
    binary = struct.pack('<I',len(vertices))+vertices+indices
    data = base64.b64encode(gzip.compress(binary,mtime=0)).decode()
    (root/(key+'.js')).write_text(f"labMesh('{key}','{data}');\n", encoding='ascii')


if __name__ == '__main__':
    for path in sorted(Path(os.environ['LAB_BLEND']).glob('*.blend')):
        bpy.ops.wm.open_mainfile(filepath=str(path),load_ui=False)
        export(path.stem)
