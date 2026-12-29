"""Run only in a fresh, content-only host prepared by Probe.ps1 (UE 5.9 Editor)."""
import os
import unreal as ue

sample = os.environ["HUSH_SAMPLE"]
door = sample == "BP_PortEchoDoor"
if not door and sample != "BP_ShadeWatchPost":
    raise ValueError(sample)
if not os.path.isfile(os.path.join(ue.Paths.project_dir(), "KitProbe.empty")):
    raise RuntimeError("This script only operates inside a new disposable Kit probe")
actors = ue.get_editor_subsystem(ue.EditorActorSubsystem)
maps = ue.EditorLoadingAndSavingUtils
asset = "/Game/HushExamples/" + sample
origin = ue.Vector(0, 0, 0)


def component(actor, cls):
    value = actor.get_component_by_class(cls)
    if not value:
        raise RuntimeError("Missing component " + str(cls))
    return value


family = "PE" if door else "SW"
palette = {}


def materials():
    # Subdirectories keep either sample removable without breaking the other one.
    directory = "/Game/HushExamples/Maps/" + family
    tools = ue.AssetToolsHelpers.get_asset_tools()
    source = ue.load_asset("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")
    library = ue.MaterialEditingLibrary
    assets = ue.get_editor_subsystem(ue.EditorAssetSubsystem)
    presets = {
        "Deck": (0.029, 0.059, 0.094), "Rim": (0.067, 0.120, 0.170),
        "Accent": (0.012, 0.72, 0.65), "Guard": (1.0, 0.32, 0.025),
        "Cover": (0.25, 0.38, 0.45), "Wall": (0.016, 0.032, 0.056),
    }
    for key, rgb in presets.items():
        name = "MI_" + family + "_" + key
        if assets.does_asset_exist(directory + "/" + name):
            raise RuntimeError("Expected an empty sample directory")
        inst = tools.create_asset(name, directory, ue.MaterialInstanceConstant, ue.MaterialInstanceConstantFactoryNew())
        library.set_material_instance_parent(inst, source)
        if not library.set_material_instance_vector_parameter_value(inst, "Color", ue.LinearColor(*rgb, 1.0)):
            raise RuntimeError("Engine basic shape material has no Color parameter")
        library.update_material_instance(inst)
        if not assets.save_loaded_asset(inst):
            raise RuntimeError("Cannot save " + name)
        palette[key] = inst


def box(x, y, height, depth=80, width=250, base=0, tint="Cover", solid=True):
    mesh = ue.load_asset("/Engine/BasicShapes/Cube.Cube")
    pos = ue.Vector(x, y, base + height / 2)
    cube = actors.spawn_actor_from_class(ue.StaticMeshActor, pos)
    c = cube.get_editor_property("static_mesh_component")
    c.set_static_mesh(mesh)
    c.set_collision_profile_name("BlockAll" if solid else "NoCollision")
    c.set_material(0, palette[tint])
    cube.set_actor_scale3d(ue.Vector(depth / 100, width / 100, height / 100))
    return cube


def caption(text, at, camera, height, rgb):
    rot = ue.MathLibrary.find_look_at_rotation(at, camera)
    label = actors.spawn_actor_from_class(ue.TextRenderActor, at, rot)
    c = component(label, ue.TextRenderComponent)
    c.set_text(text)
    c.set_world_size(float(height))
    c.set_text_render_color(ue.Color(r=rgb[0], g=rgb[1], b=rgb[2], a=255))
    for prop in ("horizontal_alignment", "vertical_alignment"):
        enum = type(c.get_editor_property(prop))
        value = next(getattr(enum, x) for x in dir(enum) if x.endswith("CENTER"))
        c.set_editor_property(prop, value)
    label.set_actor_label(text)


def view(kind, actor):
    # Only the optional maps use these material instances. The sample Blueprint itself
    # remains portable with just the engine cube and its one plugin.
    mid = 0 if door else 400
    floor = box(mid, 0, 20, 3380, 1940, -20, "Deck")
    floor.set_actor_label("Reference floor")
    box(mid, -512, 730, 3600, 24, -10, "Wall", False)
    for y in (-425, -242, 242, 421):
        box(mid, y, 1, 1520, 4, 0, "Rim", False)
    for x in range(-700, 701, 100):
        width = 31 if x % 200 == 0 else 15
        box(mid+x, 239-width/2, 1.2, 3, width, 0, "Cover", False)
    for j, tone in ((-1, "Accent"), (1, "Guard")):
        x = mid + 400 * j
        box(x, 0, 3, 136, 116, 0, "Rim", False)
        box(x, 55, 4, 136, 6, 0, tone, False)
        box(mid+260*j, 377, 1.0, 457, 5, 0, tone, False)
    if door:
        box(-400, 0, 9, 30, 30, 85, "Accent", False)
        box(400, 0, 9, 43, 43, 85, "Guard", False)
        for sign in (-1, 1):
            box(0, 114*sign, 12, 29, 32, 210, "Guard", False)
            box(0, 114*sign, 19, 29, 32, 0, "Rim", False)
        if kind != "Open":
            box(0, 0, 236, 18, 190, 0, "Cover").set_actor_label("Closed door")
            box(0, 0, 12, 20, 186, 182, "Guard", False)
    elif kind == "Crouch":
        # Marker cubes illustrate pose only. Scan reads Height Scale on the target.
        for name in ("Torso", "Helmet"):
            def find_marker():
                return next(m for m in actor.get_components_by_class(ue.StaticMeshComponent)
                            if m.get_name().split("_GEN_VARIABLE")[0] == name)
            loc = find_marker().get_editor_property("relative_location")
            size = find_marker().get_editor_property("relative_scale3d")
            find_marker().set_editor_property("relative_scale3d", ue.Vector(size.x, size.y, size.z * 0.6))
            find_marker().set_editor_property("relative_location", ue.Vector(loc.x, loc.y, loc.z * 0.6))

    if not door:
        # These colored parts are non-colliding visual aids in the level only.
        box(0, 0, 20, 48, 42, 125, "Accent", False)
        box(0, 0, 9, 34, 34, 27, "Rim", False)
        k = 0.6 if kind == "Crouch" else 1.0
        box(800, 0, 9*k, 33, 57, 132*k, "Guard", False)
        box(800, 0, 7*k, 31, 31, 164*k, "Guard", False)
        # Place the stand behind the light to keep the eye-to-body rays clear.
        box(864, 125, 334, 7, 7, 0, "Rim", False)
        box(833, 125, 7, 68, 8, 334, "Rim", False)
    light = actors.spawn_actor_from_class(ue.DirectionalLight, ue.Vector(mid, 450, 740),
                                         ue.Rotator(roll=0, pitch=-52, yaw=-120))
    key = component(light, ue.DirectionalLightComponent)
    key.set_mobility(ue.ComponentMobility.MOVABLE)
    key.set_intensity(2.0 if kind != "Dark" else 0.18)
    key.set_light_color(ue.LinearColor(0.52, 0.75, 1.0, 1.0))
    fill_actor = actors.spawn_actor_from_class(ue.PointLight, ue.Vector(mid - 150, 260, 565))
    fill = component(fill_actor, ue.PointLightComponent)
    fill.set_mobility(ue.ComponentMobility.MOVABLE)
    fill.set_intensity(450 if kind != "Dark" else 24)
    fill.set_light_color(ue.LinearColor(0.74, 0.87, 1.0, 1.0))
    aim = ue.Vector(mid, 0, 120)
    pos = ue.Vector(mid + 245, 1240, 508)
    rot = ue.MathLibrary.find_look_at_rotation(pos, aim)
    actors.spawn_actor_from_class(ue.PlayerStart, ue.Vector(mid, 2340, 140), rot)
    camera = actors.spawn_actor_from_class(ue.CameraActor, pos, rot)
    camera.set_editor_property("auto_activate_for_player", ue.AutoReceiveInput.PLAYER0)
    lens = component(camera, ue.CameraComponent)
    lens.set_field_of_view(56.0)
    pp = lens.get_editor_property("post_process_settings")
    for key, value in (("auto_exposure_method", ue.AutoExposureMethod.AEM_MANUAL),
                       ("auto_exposure_apply_physical_camera_exposure", False),
                       ("auto_exposure_bias", 0.0), ("bloom_intensity", 0.025)):
        pp.set_editor_property("override_" + key, True)
        pp.set_editor_property(key, value)
    lens.set_editor_property("post_process_settings", pp)
    lens.set_editor_property("post_process_blend_weight", 1.0)
    caption("SOURCE" if door else "OBSERVER", ue.Vector(mid - 400, 0, 208), pos, 26, (58, 243, 218))
    caption("LISTENER" if door else "TARGET", ue.Vector(mid + 400, 0, 220), pos, 26, (255, 180, 66))
    title = ("PORT ECHO" if door else "SHADE WATCH") + "    /    " + kind.upper()
    caption(title, ue.Vector(mid, 0, 357), pos, 32, (229, 241, 255))


def make_map(kind):
    path = "/Game/HushExamples/Maps/" + ("PE_" if door else "SW_") + kind
    if ue.EditorAssetLibrary.does_asset_exist(path):
        raise RuntimeError("Refusing to overwrite an existing asset " + path)
    world = maps.new_blank_map(False)
    if not world:
        raise RuntimeError("Expected a new blank map")
    bp = ue.load_class(None, asset + "." + sample + "_C")
    if not bp:
        raise RuntimeError("Missing Blueprint class " + asset)
    actor = actors.spawn_actor_from_class(bp, origin)
    if not actor:
        raise RuntimeError("Could not spawn " + asset)
    if door:
        # Any edited SCS component can cause all components of the instance to be recreated.
        # Always resolve again by class before setting the next override.
        if kind in ("Closed", "Leak", "Sealed"):
            component(actor, ue.PortEchoGateComponent).set_editor_property("open_fraction", 0.0)
        if kind in ("Leak", "Sealed"):
            component(actor, ue.PortEchoListenerComponent).set_editor_property("threshold_db", 0.0)
        if kind == "Sealed":
            component(actor, ue.PortEchoGateComponent).set_editor_property("seal_when_closed", True)
        gate = component(actor, ue.PortEchoGateComponent)
        listener = component(actor, ue.PortEchoListenerComponent)
        controls = (gate.get_editor_property("open_fraction"), listener.get_editor_property("threshold_db"),
                    gate.get_editor_property("seal_when_closed"))
        ue.log("KIT_DOOR " + kind + " " + repr(controls))
        expected = (1.0 if kind == "Open" else 0.0, 0.0 if kind in ("Leak", "Sealed") else 28.0, kind == "Sealed")
        if controls != expected:
            raise ValueError((controls, expected))
    else:
        # Occluding surfaces must have a different owner to the eye / target.
        if kind == "Turn":
            actor.set_editor_property("tags", ["DemoTurn"])
        if kind == "Dark":
            component(actor, ue.ShadeLightComponent).set_editor_property("enabled", False)
        if kind in ("Cover", "Wall", "Crouch"):
            box(684, 0, 250 if kind == "Wall" else 130)
        if kind == "Crouch":
            component(actor, ue.ShadeTargetComponent).set_editor_property("height_scale", 0.60)
    view(kind, actor)
    if not maps.save_map(world, path):
        raise RuntimeError("Could not save " + path)
    ue.log("KIT_MAP_OK " + kind)


materials()
cases = ("Open", "Closed", "Leak", "Sealed") if door else ("Lit", "Dark", "Cover", "Crouch", "Wall", "Turn")
for case in cases:
    make_map(case)
ue.log("KIT_MAPS_DONE " + sample)
