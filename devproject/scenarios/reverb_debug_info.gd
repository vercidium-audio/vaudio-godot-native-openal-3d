# AI-created

extends "res://scenarios/lib/scenario.gd"

# VAEmitter.get_reverb_debug_info() returns the SDK's processed reverb fields. The C# plugin has no equivalent, its VAEmitter.Reverb exposes the whole vaudio.Reverb

const KEYS := ["outside_percent", "returned_percent", "decay_time", "decay_time_lf", "decay_time_hf", "material_roughness", "material_absorption", "material_absorption_lf", "material_absorption_hf"]

func _init() -> void:
	scene = REVERB_ROOM

func run() -> void:
	await wait_raytraced_by_listener(root.source)
	await wait_raytraced(SETTLE_PASSES)

	var emitter: Node = null
	for child in root.source.get_children():
		if child.is_class("VAEmitter"):
			emitter = child
	check(emitter != null, "the source has no child VAEmitter")
	if emitter == null:
		return

	var info: Dictionary = emitter.get_reverb_debug_info()
	for key in KEYS:
		check(info.has(key), "get_reverb_debug_info() has no '%s' (keys: %s)" % [key, ", ".join(info.keys())])
	if failure != "":
		return

	check(info.decay_time_lf > 0.0, "decay_time_lf %f in an enclosed room" % info.decay_time_lf)
	check(info.decay_time_hf > 0.0, "decay_time_hf %f in an enclosed room" % info.decay_time_hf)
	for key in ["material_absorption", "material_absorption_lf", "material_absorption_hf"]:
		check(info[key] >= 0.0 and info[key] <= 1.0, "%s %f isn't in [0, 1]" % [key, info[key]])

	print("[devproject] decay time %.3f (LF %.3f, HF %.3f), material absorption %.3f (LF %.3f, HF %.3f)" % [info.decay_time, info.decay_time_lf, info.decay_time_hf, info.material_absorption, info.material_absorption_lf, info.material_absorption_hf])
