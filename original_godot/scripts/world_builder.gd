extends Node3D
## Kawaii Manor: rebuilt world scene. Godot 4.3+
## The forest is a broad, clean grassland with layered trees; the manor is a
## large multi-wing estate with towers, courtyards and a navigable ground floor.

const CHIMP = preload("res://assets/pink_baby_chimp.glb")
const MANOR_ASSET = preload("res://assets/pink-manor.glb")

var xr_origin: XROrigin3D
var xr_camera: XRCamera3D
var left_hand: XRController3D
var right_hand: XRController3D
var local_avatar: Node3D
var network_manager: Node
var menu_layer: CanvasLayer
var status_label: Label
var started := false
var pose_sync_timer := 0.0

func _ready() -> void:
    _setup_environment()
    _build_forest()
    _build_giant_manor()
    _build_lighting_and_details()
    _build_player()
    _build_network()
    _build_menu()
    _set_game_visible(false)
    var openxr := XRServer.find_interface("OpenXR")
    if openxr and openxr.is_initialized():
        get_viewport().use_xr = true
    elif openxr and openxr.initialize():
        get_viewport().use_xr = true
    else:
        push_warning("OpenXR runtime not detected. The project can still be previewed in desktop mode.")

func _setup_environment() -> void:
    var env := Environment.new()
    env.background_mode = Environment.BG_SKY
    var sky := Sky.new()
    var sky_mat := ProceduralSkyMaterial.new()
    sky_mat.sky_top_color = Color("#496f86")
    sky_mat.sky_horizon_color = Color("#c8d9c1")
    sky_mat.ground_bottom_color = Color("#293b2c")
    sky_mat.ground_horizon_color = Color("#78936b")
    sky_mat.sun_angle_max = 22.0
    sky_mat.energy_multiplier = 0.9
    sky.sky_material = sky_mat
    env.sky = sky
    env.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
    env.ambient_light_color = Color("#c2d6c0")
    env.ambient_light_energy = 0.72
    env.tonemap_mode = Environment.TONE_MAPPER_FILMIC
    env.fog_enabled = true
    env.fog_light_color = Color("#b9cdb0")
    env.fog_density = 0.0028
    env.glow_enabled = true
    env.glow_intensity = 0.22
    var world := WorldEnvironment.new()
    world.environment = env
    add_child(world)
    var sun := DirectionalLight3D.new()
    sun.rotation_degrees = Vector3(-48, -28, 0)
    sun.light_color = Color("#fff0d7")
    sun.light_energy = 1.15
    sun.shadow_enabled = true
    sun.directional_shadow_max_distance = 110.0
    add_child(sun)

func _mat(color: Color, roughness := 0.85, metallic := 0.0) -> StandardMaterial3D:
    var m := StandardMaterial3D.new()
    m.albedo_color = color
    m.roughness = roughness
    m.metallic = metallic
    return m

func _mesh_box(parent: Node, name: String, size: Vector3, pos: Vector3, material: Material) -> MeshInstance3D:
    var n := MeshInstance3D.new()
    n.name = name
    var mesh := BoxMesh.new()
    mesh.size = size
    n.mesh = mesh
    n.position = pos
    n.material_override = material
    parent.add_child(n)
    return n

func _mesh_cylinder(parent: Node, name: String, radius: float, height: float, pos: Vector3, material: Material, sides := 16) -> MeshInstance3D:
    var n := MeshInstance3D.new()
    n.name = name
    var mesh := CylinderMesh.new()
    mesh.top_radius = radius
    mesh.bottom_radius = radius
    mesh.height = height
    mesh.radial_segments = sides
    n.mesh = mesh
    n.position = pos
    n.material_override = material
    parent.add_child(n)
    return n

func _mesh_sphere(parent: Node, name: String, radius: float, pos: Vector3, scale: Vector3, material: Material) -> MeshInstance3D:
    var n := MeshInstance3D.new()
    n.name = name
    var mesh := SphereMesh.new()
    mesh.radius = radius
    mesh.height = radius * 2.0
    mesh.radial_segments = 12
    mesh.rings = 8
    n.mesh = mesh
    n.position = pos
    n.scale = scale
    n.material_override = material
    parent.add_child(n)
    return n

func _build_forest() -> void:
    var ground := MeshInstance3D.new()
    ground.name = "NaturalGrassland"
    var plane := PlaneMesh.new()
    plane.size = Vector2(760, 760)
    plane.subdivide_width = 64
    plane.subdivide_depth = 64
    ground.mesh = plane
    ground.position.y = -0.22
    ground.material_override = _mat(Color("#3d6841"), 1.0)
    add_child(ground)

    # A subtle, walkable clearing around the manor; no lumpy green blobs.
    var clearing := MeshInstance3D.new()
    var clear_mesh := PlaneMesh.new()
    clear_mesh.size = Vector2(250, 220)
    clearing.mesh = clear_mesh
    clearing.position = Vector3(0, -0.19, 0)
    clearing.material_override = _mat(Color("#5b824d"), 1.0)
    add_child(clearing)

    var rng := RandomNumberGenerator.new()
    rng.randomize()
    for i in range(520):
        var x := rng.randf_range(-350, 350)
        var z := rng.randf_range(-350, 350)
        if abs(x) < 82 and abs(z) < 72:
            continue
        _make_tree(Vector3(x, 0, z), rng.randf_range(0.8, 1.65), rng)
    for i in range(75):
        var x := rng.randf_range(-120, 120)
        var z := rng.randf_range(-155, 155)
        if abs(x) < 37 and abs(z) < 48:
            continue
        _make_bush(Vector3(x, 0, z), rng.randf_range(0.7, 1.4))
    # Sparse grass tufts and small flowers add texture without the lumpy "mold" look.
    var grass_mat := _mat(Color("#739b58"), 1.0)
    var flower_mat := _mat(Color("#e7c7d9"), 0.8)
    for i in range(850):
        var gx := rng.randf_range(-330, 330)
        var gz := rng.randf_range(-330, 330)
        if abs(gx) < 135 and abs(gz) < 115:
            continue
        for blade in range(2):
            var tuft := _mesh_box(self, "FineGrassBlade", Vector3(0.06, rng.randf_range(0.18, 0.42), 0.06), Vector3(gx + blade * 0.12, 0.12, gz), grass_mat)
            tuft.rotation.z = rng.randf_range(-0.25, 0.25)
        if i % 11 == 0:
            _mesh_sphere(self, "TinyForestFlower", 0.12, Vector3(gx, 0.16, gz), Vector3(1, 0.55, 1), flower_mat)
    _make_path()

func _make_tree(pos: Vector3, s: float, rng: RandomNumberGenerator) -> void:
    var trunk_mat := _mat(Color("#624a38"))
    var leaf_a := _mat(Color("#285c3d"))
    var leaf_b := _mat(Color("#397448"))
    var trunk := _mesh_cylinder(self, "ForestTreeTrunk", 0.48 * s, 6.0 * s, pos + Vector3(0, 3.0 * s, 0), trunk_mat, 10)
    trunk.rotation.z = rng.randf_range(-0.08, 0.08)
    for j in range(3):
        var crown_pos := pos + Vector3(rng.randf_range(-1.1, 1.1) * s, (5.0 + j * 1.05) * s, rng.randf_range(-1.0, 1.0) * s)
        _mesh_sphere(self, "LeafCanopy", 2.35 * s, crown_pos, Vector3(1.0, 0.9, 1.0), leaf_a if j % 2 == 0 else leaf_b)

func _make_bush(pos: Vector3, s: float) -> void:
    var green := _mat(Color("#3f7548"))
    for i in range(3):
        _mesh_sphere(self, "ForestShrub", 0.9 * s, pos + Vector3((i - 1) * 0.75 * s, 0.55 * s, 0), Vector3(1.0, 0.75, 0.9), green)

func _make_path() -> void:
    var path_mat := _mat(Color("#c6b99b"), 1.0)
    _mesh_box(self, "MainStoneApproach", Vector3(12, 0.12, 72), Vector3(0, -0.08, 70), path_mat)
    _mesh_box(self, "FrontCourtyard", Vector3(92, 0.14, 30), Vector3(0, -0.06, 31), path_mat)
    var edge_mat := _mat(Color("#8a9c70"))
    for side in [-1, 1]:
        for i in range(18):
            _mesh_sphere(self, "PathBorderShrub", 0.8, Vector3(side * 8.4, 0.45, 39 + i * 3.5), Vector3(1.1, 0.75, 1.1), edge_mat)

func _build_giant_manor() -> void:
    var manor := Node3D.new()
    manor.name = "GrandKawaiiManor"
    add_child(manor)
    var stone := _mat(Color("#f1d9df"), 0.78)
    var trim := _mat(Color("#fff0e9"), 0.65)
    var roof := _mat(Color("#754d70"), 0.72)
    var dark := _mat(Color("#332b3d"), 0.5)
    var glass := StandardMaterial3D.new()
    glass.albedo_color = Color("#a7d9e7")
    glass.metallic = 0.12
    glass.roughness = 0.18
    glass.emission_enabled = true
    glass.emission = Color("#6a9fb4")
    glass.emission_energy_multiplier = 0.22

    # Main block: broad footprint, three full floors, plus a central fourth-floor keep.
    # Open shell construction leaves an actual interior volume rather than a solid block.
    _mesh_box(manor, "MainGroundFloor", Vector3(92, 0.7, 54), Vector3(0, 0, 0), trim)
    _mesh_box(manor, "MainRearWall", Vector3(92, 30, 0.8), Vector3(0, 15, -26.8), stone)
    _mesh_box(manor, "MainLeftWall", Vector3(0.8, 30, 54), Vector3(-45.8, 15, 0), stone)
    _mesh_box(manor, "MainRightWall", Vector3(0.8, 30, 54), Vector3(45.8, 15, 0), stone)
    _mesh_box(manor, "MainFrontLeftWingWall", Vector3(32, 30, 0.8), Vector3(-30, 15, 26.8), stone)
    _mesh_box(manor, "MainFrontRightWingWall", Vector3(32, 30, 0.8), Vector3(30, 15, 26.8), stone)
    _mesh_box(manor, "EntranceLintel", Vector3(26, 6, 0.8), Vector3(0, 27, 26.8), stone)
    for floor in range(3):
        var y := 4.2 + floor * 6.1
        _mesh_box(manor, "FrontFloorBand", Vector3(94, 0.42, 1.1), Vector3(0, y, 27.4), trim)
        _mesh_box(manor, "RearFloorBand", Vector3(94, 0.42, 1.1), Vector3(0, y, -27.4), trim)
    # Long wings make the footprint much larger than a normal house or shop.
    for side in [-1, 1]:
        _mesh_box(manor, "WingGroundFloor", Vector3(30, 0.7, 26), Vector3(side * 42, 0, -1), trim)
        _mesh_box(manor, "WingFrontWall", Vector3(30, 17, 0.7), Vector3(side * 42, 8.5, 12), stone)
        _mesh_box(manor, "WingRearWall", Vector3(30, 17, 0.7), Vector3(side * 42, 8.5, -14), stone)
        _mesh_box(manor, "WingOuterWall", Vector3(0.7, 17, 26), Vector3(side * 57, 8.5, -1), stone)
        _mesh_box(manor, "WingRoof", Vector3(33, 1.2, 29), Vector3(side * 42, 17.8, -1), roof)
        _mesh_box(manor, "WingCornice", Vector3(31, 0.5, 27), Vector3(side * 42, 16.8, -1), trim)
        for floor in range(3):
            var y := 3.2 + floor * 5.4
            _mesh_box(manor, "WingWindowStrip", Vector3(28, 1.8, 0.18), Vector3(side * 42, y, 12.12), glass)
    _mesh_box(manor, "MainRoof", Vector3(61, 1.4, 37), Vector3(0, 21.7, 0), roof)
    _mesh_box(manor, "UpperKeep", Vector3(24, 9, 20), Vector3(0, 26.5, -1), stone)
    _mesh_box(manor, "KeepRoof", Vector3(27, 1.2, 23), Vector3(0, 31.6, -1), roof)
    _mesh_box(manor, "GrandEntrance", Vector3(13, 12, 2.0), Vector3(0, 6, 18.2), trim)
    _mesh_box(manor, "EntranceDoor", Vector3(5.2, 8.2, 0.35), Vector3(0, 4.1, 19.35), dark)

    # Extra estate-scale wings, gallery halls, covered walkways and grand courtyard.
    for side in [-1, 1]:
        _mesh_box(manor, "GrandGalleryWing", Vector3(52, 0.7, 42), Vector3(side * 91, 0, -18), trim)
        _mesh_box(manor, "GalleryRearWall", Vector3(52, 25, 0.8), Vector3(side * 91, 12.5, -38.8), stone)
        _mesh_box(manor, "GalleryOuterWall", Vector3(0.8, 25, 42), Vector3(side * 117, 12.5, -18), stone)
        _mesh_box(manor, "GalleryRoof", Vector3(56, 1.5, 46), Vector3(side * 91, 26, -18), roof)
        _mesh_box(manor, "ConnectingArcade", Vector3(24, 0.6, 16), Vector3(side * 65, 0.2, 18), trim)
        for i in range(8):
            _mesh_cylinder(manor, "GalleryPillar", 1.15, 18, Vector3(side * (68 + i * 6.2), 9, 20), trim, 12)
    _mesh_box(manor, "GrandBallroomFloor", Vector3(70, 0.8, 64), Vector3(0, 0.25, -70), trim)
    _mesh_box(manor, "BallroomRearWall", Vector3(70, 28, 0.8), Vector3(0, 14, -102), stone)
    _mesh_box(manor, "BallroomRoof", Vector3(74, 1.5, 68), Vector3(0, 28.5, -70), roof)
    _mesh_box(manor, "RoseGardenCourtyard", Vector3(125, 0.18, 85), Vector3(0, -0.1, 70), _mat(Color("#71905d")))
    for side in [-1, 1]:
        for i in range(12):
            _mesh_cylinder(manor, "CourtyardGardenColumn", 0.35, 2.6, Vector3(side * (16 + i * 4.2), 1.3, 70), trim, 8)

    # Four tall corner towers, each with visible roof cap and vertical window bays.
    for side_x in [-1, 1]:
        for side_z in [-1, 1]:
            var p := Vector3(side_x * 48, 0, side_z * 17)
            _mesh_cylinder(manor, "ManorTower", 5.2, 29, p + Vector3(0, 14.5, 0), stone, 20)
            _mesh_cylinder(manor, "TowerRoof", 6.0, 5.5, p + Vector3(0, 31.5, 0), roof, 20)
            _mesh_cylinder(manor, "TowerCrown", 1.0, 4.5, p + Vector3(0, 36, 0), trim, 12)
            for floor in range(4):
                _mesh_box(manor, "TowerWindow", Vector3(1.3, 2.7, 0.22), p + Vector3(0, 5.5 + floor * 5.7, 5.22), glass)
    # Repeated windows and pilasters make the scale legible.
    for side in [-1, 1]:
        for i in range(9):
            var x := side * (4.0 + i * 5.5)
            for floor in range(3):
                var y := 3.0 + floor * 6.0
                _mesh_box(manor, "TallManorWindow", Vector3(2.8, 3.3, 0.22), Vector3(x, y, 17.22), glass)
                _mesh_box(manor, "WindowFrameTop", Vector3(3.3, 0.22, 0.32), Vector3(x, y + 1.8, 17.2), trim)
    # Two courtyards and a wide front stair.
    _mesh_box(manor, "FrontTerrace", Vector3(80, 0.7, 18), Vector3(0, 0.0, 27), trim)
    for step in range(7):
        _mesh_box(manor, "EntranceStair", Vector3(18 - step * 1.1, 0.35, 2.0), Vector3(0, -0.5 + step * 0.34, 34 + step * 1.8), trim)
    var chandelier := OmniLight3D.new()
    chandelier.position = Vector3(0, 13, 18)
    chandelier.light_color = Color("#ffb8d4")
    chandelier.light_energy = 5.0
    chandelier.omni_range = 32
    manor.add_child(chandelier)

    # Retain the supplied manor mesh as a decorative interior landmark, scaled modestly.
    if MANOR_ASSET:
        var imported := MANOR_ASSET.instantiate()
        imported.name = "OriginalManorDetail"
        imported.scale = Vector3(0.32, 0.32, 0.32)
        imported.position = Vector3(0, 0.2, -5)
        manor.add_child(imported)

func _process(delta: float) -> void:
    if started and network_manager and xr_origin:
        pose_sync_timer += delta
        if pose_sync_timer >= 0.05:
            pose_sync_timer = 0.0
            network_manager.send_pose(xr_origin.global_position, xr_origin.rotation)

func _build_lighting_and_details() -> void:
    var rng := RandomNumberGenerator.new()
    rng.randomize()
    for i in range(34):
        var lamp := OmniLight3D.new()
        lamp.position = Vector3(rng.randf_range(-90, 90), rng.randf_range(2, 7), rng.randf_range(-100, 100))
        lamp.light_color = Color("#e9ffd0")
        lamp.light_energy = 0.45
        lamp.omni_range = 5.5
        add_child(lamp)
    for side in [-1, 1]:
        for i in range(14):
            var lantern := OmniLight3D.new()
            lantern.position = Vector3(side * 9.0, 2.2, 36 + i * 4.0)
            lantern.light_color = Color("#ffe0aa")
            lantern.light_energy = 0.8
            lantern.omni_range = 5.0
            add_child(lantern)

func _build_player() -> void:
    xr_origin = XROrigin3D.new()
    xr_origin.name = "XROrigin3D"
    xr_origin.position = Vector3(0, 0.1, 58)
    xr_origin.set_script(load("res://scripts/gorilla_locomotion.gd"))
    add_child(xr_origin)
    xr_camera = XRCamera3D.new()
    xr_camera.name = "XRCamera3D"
    xr_camera.position.y = 1.65
    xr_origin.add_child(xr_camera)
    left_hand = XRController3D.new()
    left_hand.name = "LeftHand"
    left_hand.tracker = "left_hand"
    xr_origin.add_child(left_hand)
    right_hand = XRController3D.new()
    right_hand.name = "RightHand"
    right_hand.tracker = "right_hand"
    xr_origin.add_child(right_hand)

    local_avatar = CHIMP.instantiate()
    local_avatar.name = "PlayerWearableAvatar"
    local_avatar.scale = Vector3(0.82, 0.82, 0.82)
    local_avatar.position = Vector3(0, -1.48, -0.28)
    xr_origin.add_child(local_avatar)
    _attach_avatar_tracking(local_avatar)

func _attach_avatar_tracking(avatar: Node3D) -> void:
    # The supplied GLB contains a real ChimpArmature skin with head and arm bones.
    # This keeps the character centered on the tracked player rather than floating
    # as a detached preview model.
    var skeleton := _find_skeleton(avatar)
    if skeleton:
        var tracker := Node.new()
        tracker.name = "AvatarPoseDriver"
        tracker.set_script(load("res://scripts/avatar_pose_driver.gd"))
        tracker.set("camera_path", NodePath("../../XRCamera3D"))
        tracker.set("left_controller_path", NodePath("../../LeftHand"))
        tracker.set("right_controller_path", NodePath("../../RightHand"))
        avatar.add_child(tracker)

func _find_skeleton(root: Node) -> Skeleton3D:
    if root is Skeleton3D:
        return root
    for child in root.get_children():
        var found := _find_skeleton(child)
        if found:
            return found
    return null

func _build_network() -> void:
    network_manager = Node.new()
    network_manager.name = "NetworkManager"
    network_manager.set_script(load("res://scripts/network_manager.gd"))
    add_child(network_manager)

func _build_menu() -> void:
    menu_layer = CanvasLayer.new()
    menu_layer.layer = 20
    add_child(menu_layer)
    var panel := PanelContainer.new()
    panel.name = "BootMenu"
    panel.set_anchors_preset(Control.PRESET_CENTER)
    panel.position = Vector2(-310, -255)
    panel.size = Vector2(620, 510)
    var style := StyleBoxFlat.new()
    style.bg_color = Color("#101a25")
    style.border_color = Color("#ffb6d4")
    style.set_border_width_all(2)
    style.set_corner_radius_all(30)
    style.content_margin_left = 30
    style.content_margin_right = 30
    style.content_margin_top = 24
    style.content_margin_bottom = 24
    panel.add_theme_stylebox_override("panel", style)
    menu_layer.add_child(panel)
    var column := VBoxContainer.new()
    column.add_theme_constant_override("separation", 12)
    panel.add_child(column)
    var title := Label.new()
    title.text = "KAWAII MANOR\nGRAND ESTATE"
    title.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
    title.add_theme_font_size_override("font_size", 38)
    title.add_theme_color_override("font_color", Color("#ffe5ee"))
    column.add_child(title)
    var subtitle := Label.new()
    subtitle.text = "A MYSTERIOUS WORLD • EXPLORE TOGETHER"
    subtitle.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
    subtitle.add_theme_font_size_override("font_size", 13)
    subtitle.add_theme_color_override("font_color", Color("#b9d8c0"))
    column.add_child(subtitle)
    _add_menu_button(column, "PLAY • ENTER THE MANOR", _start_game)
    _add_menu_button(column, "MULTIPLAYER • HOST ROOM", _host_game)
    _add_menu_button(column, "MULTIPLAYER • JOIN ROOM", _join_game)
    _add_menu_button(column, "QUIT", _quit_game)
    status_label = Label.new()
    status_label.text = "Single player + LAN multiplayer prototype\nOpenXR headset support • Desktop preview"
    status_label.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
    status_label.add_theme_color_override("font_color", Color("#d3e7d2"))
    status_label.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
    column.add_child(status_label)

func _add_menu_button(parent: VBoxContainer, caption: String, action: Callable) -> void:
    var button := Button.new()
    button.text = caption
    button.custom_minimum_size = Vector2(0, 48)
    button.add_theme_font_size_override("font_size", 17)
    button.add_theme_color_override("font_color", Color("#293b32"))
    var normal := StyleBoxFlat.new()
    normal.bg_color = Color("#eacbd6")
    normal.set_corner_radius_all(12)
    normal.content_margin_top = 8
    normal.content_margin_bottom = 8
    button.add_theme_stylebox_override("normal", normal)
    var hover := normal.duplicate()
    hover.bg_color = Color("#fff0d8")
    button.add_theme_stylebox_override("hover", hover)
    button.pressed.connect(action)
    parent.add_child(button)

func _set_game_visible(value: bool) -> void:
    started = value
    if menu_layer:
        menu_layer.visible = not value

func _start_game() -> void:
    _set_game_visible(true)
    if status_label:
        status_label.text = "Exploring the manor"

func _host_game() -> void:
    var ok: bool = network_manager.host_game()
    status_label.text = "Room hosted on port 2456" if ok else "Could not host. Check network permissions."

func _join_game() -> void:
    var ok: bool = network_manager.join_game("127.0.0.1")
    status_label.text = "Connecting to localhost test room..." if ok else "Could not connect. Host address can be set in network_manager.gd."

func _quit_game() -> void:
    get_tree().quit()
