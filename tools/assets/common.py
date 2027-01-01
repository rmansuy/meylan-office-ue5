"""What the other files of this folder share."""
import os

import unreal

IMPORT = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "Import")
LIBRARY = unreal.MaterialEditingLibrary
ASSETS = unreal.AssetToolsHelpers.get_asset_tools()


def fresh(path, kind, factory):
    """An empty asset at this path, in place of the one already there."""
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        unreal.EditorAssetLibrary.delete_asset(path)
    folder, name = path.rsplit("/", 1)
    return ASSETS.create_asset(name, folder, kind, factory)


def import_files(folder, target):
    tasks = []
    for name in sorted(os.listdir(folder)):
        if name.startswith(".") or name.endswith(".txt"):
            continue
        task = unreal.AssetImportTask()
        task.filename = os.path.join(folder, name)
        task.destination_path = target
        task.destination_name = os.path.splitext(name)[0]
        task.automated = task.replace_existing = task.save = True
        tasks.append(task)
    ASSETS.import_asset_tasks(tasks)
    made = [unreal.load_asset(target + "/" + task.destination_name) for task in tasks]
    if None in made:
        raise RuntimeError("an import failed in " + folder)
    return made


class Graph:
    def __init__(self, path):
        self.material = fresh(path, unreal.Material, unreal.MaterialFactoryNew())
        self.path = path
        self.count = 0

    def node(self, kind, **properties):
        node = LIBRARY.create_material_expression(self.material, kind, -900, self.count * 90)
        self.count += 1
        for name, value in properties.items():
            node.set_editor_property(name, value)
        return node

    def scalar(self, name, value=0.0):
        return self.node(unreal.MaterialExpressionScalarParameter, parameter_name=name, default_value=value)

    def link(self, node, output, target, name=""):
        if not LIBRARY.connect_material_expressions(node, output, target, name):
            raise RuntimeError("cannot connect " + name)

    def code(self, name, text, inputs, outputs):
        """Lines of shader that give a color. inputs: name: node. outputs: name: how many numbers."""
        kinds = {1: unreal.CustomMaterialOutputType.CMOT_FLOAT1, 3: unreal.CustomMaterialOutputType.CMOT_FLOAT3}
        node = self.node(unreal.MaterialExpressionCustom, code=text, output_type=kinds[3], description=name)
        pins, more = [], []
        for pin in inputs:
            entry = unreal.CustomInput()
            entry.set_editor_property("input_name", pin)
            pins.append(entry)
        for output, size in outputs.items():
            entry = unreal.CustomOutput()
            entry.set_editor_property("output_name", output)
            entry.set_editor_property("output_type", kinds[size])
            more.append(entry)
        node.set_editor_property("inputs", pins)
        node.set_editor_property("additional_outputs", more)
        for pin, source in inputs.items():
            self.link(source, "", node, pin)
        return node

    def result(self, node, output, target):
        if not LIBRARY.connect_material_property(node, output, target):
            raise RuntimeError("cannot connect a result")

    def finish(self):
        LIBRARY.recompile_material(self.material)
        unreal.EditorAssetLibrary.save_loaded_asset(self.material)
