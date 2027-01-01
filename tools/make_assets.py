"""Makes what the game needs in Content: textures, sounds, materials and the level.

Run it with tools/make_assets.sh. It replaces what it made before, and leaves the rest alone.
"""
import os
import sys

import unreal

sys.path.insert(0, os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "tools"))
sys.dont_write_bytecode = True

from assets.common import IMPORT, import_files
from assets.level import make_level
from assets.materials import make_block, make_blood, make_fall, make_fire, make_glass, make_land, make_mark, make_puddle, make_puff, make_stars, make_surface
from assets.models import import_furniture, import_pickups, import_trees, import_vehicles, import_weapon
from assets.people import fit_all_animations, import_people


def import_all():
    for folder in ("surfaces", "posters", "screens", "characters", "menu"):
        for texture in import_files(os.path.join(IMPORT, folder), "/Game/Textures/" + folder):
            if folder == "surfaces":  # slopes and heights, not colors
                texture.set_editor_property("srgb", False)
                small = texture.blueprint_get_size_x() <= 256
                texture.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_VECTOR_DISPLACEMENTMAP if small
                                            else unreal.TextureCompressionSettings.TC_BC7)
            unreal.EditorAssetLibrary.save_loaded_asset(texture)
    import_files(os.path.join(IMPORT, "sounds"), "/Game/Sounds")
    import_files(os.path.join(IMPORT, "music"), "/Game/Music")


def make_materials():
    make_surface("M_Surface", False)
    make_surface("M_SurfaceInstanced", True)
    make_glass()
    make_block()
    make_land()
    make_puff()
    make_fire()
    make_stars()
    make_mark()
    make_blood()
    make_puddle()
    make_fall()


STEPS = {"import": import_all, "furniture": import_furniture, "trees": import_trees, "vehicles": import_vehicles,
         "weapon": import_weapon, "pickups": import_pickups, "people": import_people, "animations": fit_all_animations, "materials": make_materials, "level": make_level}
for step in sys.argv[1:] or STEPS:
    STEPS[step]()
    unreal.log_warning("MADE " + step)
