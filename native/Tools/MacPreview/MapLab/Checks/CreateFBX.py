"""Run in Blender --background --factory-startup to create a neutral FBX test."""
from pathlib import Path
import bpy,sys
folder=Path(sys.argv[-1]).resolve()
bpy.ops.wm.read_factory_settings(use_empty=True)
mesh=bpy.data.meshes.new("Apron")
mesh.from_pydata([(0,0,0),(300,0,0),(300,80,10),(0,80,10)],[],[(0,1,2,3)])
mesh.update()
ob=bpy.data.objects.new('Test',mesh)
bpy.context.collection.objects.link(ob)
ob.location=(125.,48.,30.)
bpy.ops.export_scene.fbx(filepath=str(folder/'场地.fbx'),bake_anim=False,object_types={'MESH'})
