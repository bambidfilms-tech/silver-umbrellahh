extends Node
## Drives the imported skinned chimp toward the player's headset and tracked hands.
@export var skeleton_path: NodePath
@export var camera_path: NodePath
@export var left_controller_path: NodePath
@export var right_controller_path: NodePath
var skeleton: Skeleton3D
var camera: XRCamera3D
var left_controller: XRController3D
var right_controller: XRController3D
var bone_ids := {}

func _ready() -> void:
    skeleton = _find_skeleton(get_parent())
    camera = get_node_or_null(camera_path) as XRCamera3D
    left_controller = get_node_or_null(left_controller_path) as XRController3D
    right_controller = get_node_or_null(right_controller_path) as XRController3D
    if skeleton:
        for bone_name in ["Head", "UpperArm.L", "ForeArm.L", "Hand.L", "UpperArm.R", "ForeArm.R", "Hand.R"]:
            bone_ids[bone_name] = skeleton.find_bone(bone_name)

func _find_skeleton(root: Node) -> Skeleton3D:
    if root is Skeleton3D:
        return root
    for child in root.get_children():
        var found := _find_skeleton(child)
        if found:
            return found
    return null

func _process(_delta: float) -> void:
    if not skeleton:
        return
    # Bone rotations follow the headset and controller orientations. Position is
    # left to the authored skin bind so the GLB's proportions remain intact.
    if camera:
        var head_id: int = bone_ids.get("Head", -1)
        if head_id >= 0:
            var local_basis := skeleton.global_transform.basis.inverse() * camera.global_transform.basis
            skeleton.set_bone_pose_rotation(head_id, local_basis.get_rotation_quaternion())
    _drive_arm("UpperArm.L", "ForeArm.L", "Hand.L", left_controller)
    _drive_arm("UpperArm.R", "ForeArm.R", "Hand.R", right_controller)

func _drive_arm(upper_name: String, fore_name: String, hand_name: String, controller: XRController3D) -> void:
    if not controller:
        return
    var hand_id: int = bone_ids.get(hand_name, -1)
    if hand_id >= 0:
        var local_basis := skeleton.global_transform.basis.inverse() * controller.global_transform.basis
        skeleton.set_bone_pose_rotation(hand_id, local_basis.get_rotation_quaternion())
