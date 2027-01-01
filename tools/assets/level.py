"""The level: the office, the sun, the sky and the camera settings."""
import unreal


def make_level():
    path = "/Game/Maps/Meylan"
    levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        levels.load_level(path)
        actors.destroy_actors(actors.get_all_level_actors())
    elif not levels.new_level(path):
        raise RuntimeError("cannot make the level")

    def add(kind, name, rotation=unreal.Rotator()):
        actor = actors.spawn_actor_from_class(kind, unreal.Vector(0, 0, 0), rotation)
        actor.set_actor_label(name)
        return actor

    add(unreal.OfficeActor, "Office")
    # The sun of the first game: to (0.35, 0.8, -0.5) in the axes of the rules.
    to_sun = unreal.Vector(0.5, 0.35, 0.8)
    sun = add(unreal.DirectionalLight, "Sun", unreal.MathLibrary.make_rot_from_x(to_sun * -1.0)).get_component_by_class(unreal.DirectionalLightComponent)
    sun.set_mobility(unreal.ComponentMobility.MOVABLE)
    sun.set_editor_property("intensity", 8.0)
    sun.set_editor_property("use_temperature", True)
    sun.set_editor_property("temperature", 5000.0)
    sun.set_editor_property("atmosphere_sun_light", True)
    add(unreal.SkyAtmosphere, "Sky")
    sky = add(unreal.SkyLight, "SkyLight").get_component_by_class(unreal.SkyLightComponent)
    sky.set_mobility(unreal.ComponentMobility.MOVABLE)
    sky.set_editor_property("real_time_capture", True)
    fog = add(unreal.ExponentialHeightFog, "Fog").get_component_by_class(unreal.ExponentialHeightFogComponent)
    fog.set_editor_property("fog_density", 0.004)
    fog.set_editor_property("fog_height_falloff", 0.05)

    volume = add(unreal.PostProcessVolume, "Picture")
    volume.set_editor_property("unbound", True)
    settings = volume.get_editor_property("settings")
    for name, value in {
        "auto_exposure_min_brightness": -2.5, "auto_exposure_max_brightness": 2.5, "auto_exposure_bias": 0.4,
        "auto_exposure_speed_up": 4.0, "auto_exposure_speed_down": 3.0, "bloom_intensity": 0.35, "motion_blur_amount": 0.0,
        "vignette_intensity": 0.2, "color_saturation": unreal.Vector4(1, 1, 1, 0.86),
    }.items():
        settings.set_editor_property("override_" + name, True)
        settings.set_editor_property(name, value)
    volume.set_editor_property("settings", settings)
    levels.save_current_level()
