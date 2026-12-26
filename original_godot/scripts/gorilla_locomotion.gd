extends XROrigin3D
## Basic arm-swing locomotion scaffold. Tune on the target headset.
@export var push_strength := 2.1
@export var max_speed := 3.8
@export var friction := 5.0
var velocity := Vector3.ZERO
var previous_left := Vector3.ZERO
var previous_right := Vector3.ZERO

func _physics_process(delta: float) -> void:
    var left := get_node_or_null("LeftHand") as XRController3D
    var right := get_node_or_null("RightHand") as XRController3D
    if left == null or right == null:
        return
    var movement := Vector3.ZERO
    if previous_left != Vector3.ZERO:
        movement += previous_left - left.global_position
    if previous_right != Vector3.ZERO:
        movement += previous_right - right.global_position
    movement.y = 0.0
    velocity += movement * push_strength / maxf(delta, 0.001)
    velocity = velocity.limit_length(max_speed)
    global_position += velocity * delta
    velocity = velocity.move_toward(Vector3.ZERO, friction * delta)
    previous_left = left.global_position
    previous_right = right.global_position
