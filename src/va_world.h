// AI-created

#pragma once

#include <godot_cpp/classes/collision_shape3d.hpp>
#include <godot_cpp/classes/csg_box3d.hpp>
#include <godot_cpp/classes/csg_cylinder3d.hpp>
#include <godot_cpp/classes/csg_sphere3d.hpp>
#include <godot_cpp/classes/mesh_instance3d.hpp>
#include <godot_cpp/classes/node3d.hpp>
#include <godot_cpp/core/property_info.hpp>
#include <godot_cpp/variant/color.hpp>
#include <godot_cpp/variant/packed_string_array.hpp>
#include <godot_cpp/variant/utility_functions.hpp>
#include <godot_cpp/variant/vector3.hpp>

extern "C"
{
#include <vaudio.h>
}

#include "backend/va_audio_backend.h"
#include "backend/va_audio_objects.h"
#include "backend/va_audio_types.h"
#include "va_conversions.h"
#include "va_debug_window_check.h"
#include "va_engine_util.h"
#include "va_primitive_ref.h"

#include <memory>
#include <unordered_map>
#include <vector>

using namespace godot;

// Metadata keys used to tag scene-tree nodes with vaudio material/primitive/propagate state. Defined once in common/va_world_primitives_common.cpp since they're dimension-agnostic; declared here (file scope, not namespaced, matching how they're called unqualified from within namespace va_godot) so each repo's own va_world_primitives.cpp (whose create_primitive/add_primitive/remove_primitive overloads differ per dimension) can still read/write the same metadata.
const StringName &PrimitiveMetaKey();
const StringName &MaterialMetaKey();
const StringName &UseFlatTransmissionMetaKey();
const StringName &PropagateMetaKey();

namespace va_godot
{

class VACustomMaterial;
class VAEmitter;
class VAListener;

// Controls which child nodes a material applies to. Does not affect child nodes that have their own material
enum class PropagateMode
{
    All,
    Colliders,
    Visuals,
};

constexpr const char *MISSING_LISTENER_HINT = "Ensure the VAListener node is created and is a sibling or child node of VAWorld.";

// Name collision: the vaudio C SDK's opaque handle type is also called "VAWorld" (global namespace); inside va_godot, 'VAWorld' means this class and '::VAWorld' the SDK handle.
// This is a Node3D purely so the editor can draw a gizmo for the bounds_position/bounds_size AABB (see VAWorldGizmoPlugin) - the node's own transform is otherwise unused by vaudio.
class VAWorld : public Node3D, public VADeviceListener
{
    GDCLASS(VAWorld, Node3D);

private:
    ::VAWorld *world = nullptr;

    // Material id -> name. Names rather than node pointers, since a VACustomMaterial can be freed while the world keeps using its material
    std::unordered_map<int, String> custom_materials;

    // The current VAListener. All listeners share one SDK emitter handle, and only this one points at it.
    va_godot::VAEmitter *listener = nullptr;

    // Every VAListener attached to this world, current or not. The first is promoted when the current listener leaves the tree.
    std::vector<va_godot::VAListener *> listeners;

    // Contains every non-listener emitter. When the listener is finally added, this list is processed
    std::vector<va_godot::VAEmitter *> registered_emitters;

    // (Re-)adds every registered_emitters entry as a target of the current listener. Safe to call repeatedly - vaEmitterAddTarget treats an existing target as a no-op.
    void wire_pending_targets();

    bool wire_pending_targets_queued = false;

    // nullptr while there is no audio backend
    std::unique_ptr<VAReverbEffect> listener_reverb_effect;

    // A grouped reverb's reverb effect, with the gain and pan last calculated for it, which it keeps while its reverb has no listener-relative results
    struct GroupedReverbEffect
    {
        std::unique_ptr<VAReverbEffect> effect;
        float gain = 1.0f;
        Vector3 pan;
    };

    std::vector<GroupedReverbEffect> grouped_reverb_effects;

    // Released and recreated in place across a full device recreation, since players and emitters hold pointers to them
    void release_effects() override;
    void recreate_effects() override;

    // Where a grouped reverb's reverb comes from relative to the listener, from its listener-relative direction. Per dimension, used by on_reverb_updated
    Vector3 get_grouped_reverb_pan(const VAVector &relative_direction) const;

    static void on_reverb_updated_trampoline(::VAWorld *world);
    void on_reverb_updated();

    bool warned_missing_listener = false;

    bool is_shutting_down = false;

    bool pending_shutdown = false;
    int raytrace_count = 0;
    bool rendering_enabled = true;
    float visualisation_scale = 1.0f;
    bool sync_viewport = true;

    void send_viewport_camera_to_running_game();

    void init_scene();
    void on_node_added(Node *node);
    void on_node_removed(Node *node);

    // If this node was rotated or scaled while parented to another node and then unparented, we need to reset rotation and scale back to default
    void normalize_transform();

    // Reports unknown material metadata strings when in the editor, not used at runtime.
    void validate_materials_in_editor(Node *node);

    VAMaterialType get_material(Node *node, bool warn_unknown = true);
    void resolve_inherited(Node *node, VAMaterialType &material, bool &use_flat_transmission, PropagateMode &filter);

    void add_primitive(Node *node, VAMaterialType material, bool use_flat_transmission, PropagateMode propagateMode, bool recursive);
    void remove_primitive(Node *node, bool recursive);

    // The highest ancestor of node sitting directly under the scene tree root, or nullptr if node isn't under the tree.
    Node *top_level_scene_node(Node *node);

    // Re-scans the scene tree and rebuilds every primitive. Invoked when render_layers / collision_layers change at runtime.
    void rebuild_primitives();

    // Reads this node's own propagate metadata, falling back to the mode inherited from an ancestor.
    static PropagateMode read_propagate_mode(Node *node, PropagateMode inherited);

    // Whether a cascading material reaches this node, given a filter declared on an ancestor. Not static - reads render_layers / collision_layers.
    bool passes_propagation_filter(Node *node, PropagateMode propagateMode);

    VAPrimitiveRef *attach_watcher(Node3D *node, void *primitive, VAPrimitiveKind kind, std::function<void()> update);

    void create_primitive(CSGBox3D *csg_box, VAMaterialType material);
    void create_primitive(CSGCylinder3D *csg_cylinder, VAMaterialType material);
    void create_primitive(CSGSphere3D *csg_sphere, VAMaterialType material);
    void create_primitive(CollisionShape3D *collision_shape, VAMaterialType material);
    void create_primitive(MeshInstance3D *mesh_instance, VAMaterialType material, bool use_flat_transmission);

    void update_collision_shape_primitive(CollisionShape3D *collision_shape, VAPrimitiveRef *ref);
    void on_collision_shape_changed(CollisionShape3D *collision_shape);
    void on_mesh_instance_changed(MeshInstance3D *mesh_instance, VAMaterialType material, bool use_flat_transmission);

    // A VAMesh built once per Godot Mesh/Shape3D resource and shared by every mesh primitive created from it. Stored on the world rather than as resource metadata, since a VAMesh can only belong to one world
    struct SharedMesh
    {
        ::VAMesh *mesh = nullptr;
        Ref<Resource> resource;
        int reference_count = 0;
    };

    // Keyed by the resource's instance id. Runtime edits to a Mesh resource (e.g. ArrayMesh surfaces) aren't detected, so nodes keep its old triangles until they're re-added
    std::unordered_map<uint64_t, SharedMesh *> shared_meshes;

    // read_triangles is only called if the resource doesn't have a shared mesh yet. Returns nullptr if it has no triangles or creation failed
    VAMeshPrimitive *create_shared_mesh_primitive(const Ref<Resource> &resource, std::function<std::vector<VAVector>(VAVector &, VAVector &)> read_triangles, VAMaterialType material, const VAMatrix &transform, Node *node, SharedMesh *&out_shared_mesh);
    void release_shared_mesh(SharedMesh *shared_mesh);

    // Adds a primitive from create_shared_mesh_primitive to the world. On failure it's destroyed and its shared mesh released
    bool add_shared_mesh_primitive(VAMeshPrimitive *prim, SharedMesh *shared_mesh, Node *node, const String &context);

    // create_shared_mesh_primitive + add_shared_mesh_primitive for a CollisionShape3D's shape resource, warning "<class> <name> will not affect raytracing as <empty_reason>" if it has no triangles
    VAMeshPrimitive *add_shape_mesh_primitive(CollisionShape3D *collision_shape, const Ref<Shape3D> &shape, const char *kind_name, std::function<std::vector<VAVector>(VAVector &, VAVector &)> read_triangles, const char *empty_reason, VAMaterialType material, const VAMatrix &transform, SharedMesh *&out_shared_mesh);

    // Stops new primitives reusing this shared mesh, e.g. after its Shape3D changed. Existing primitives keep it until they're removed
    void invalidate_shared_mesh(SharedMesh *shared_mesh);

protected:
    static void _bind_methods();

public:
    VAWorld();
    ~VAWorld();

    void _ready() override;
    void _exit_tree() override;
    void _process(double delta) override;
    void _notification(int what);
    void _validate_property(PropertyInfo &p_property) const;

    ::VAWorld *get_handle() const
    {
        return world;
    }

    bool register_custom_material(va_godot::VACustomMaterial *material);

    void sync_primitive(Node *node);

    static PackedStringArray get_builtin_material_names();

    static String get_material_meta_key();

    static String get_use_flat_transmission_meta_key();

    static String get_propagate_meta_key();

    void register_emitter(va_godot::VAEmitter *emitter, bool is_main_listener);

    void unregister_pending_target(va_godot::VAEmitter *emitter);

    void register_listener(va_godot::VAListener *node);

    void unregister_listener(va_godot::VAListener *node);

    // Hands the shared listener handle over to node
    void set_current_listener(va_godot::VAListener *node);

    // If node is the current listener, hands the shared listener handle over to another attached listener (if any)
    void release_current_listener(va_godot::VAListener *node);

    bool export_to_file(const String &file_path);

    va_godot::VAEmitter *get_listener() const
    {
        return listener;
    }

    VAReverbEffect *get_reverb_effect(::VAEmitter *emitter);

    // Whether the current listener's reverb effect has its first reverb, or never will: no reverb effect, no reverb rays, or outside the bounds. False with no listener. VASourceRelative waits for this
    bool is_listener_reverb_ready() const;

    // Warns once per source (warned tracks it) that uses the listener's reverb effect while the current listener casts no reverb rays, as it then plays without reverb
    void warn_if_listener_casts_no_reverb_rays(const Node *source, bool &warned) const;

    int get_grouped_reverb_count() const;
    float get_grouped_reverb_gain_lf(int index) const;
    float get_grouped_reverb_gain_hf(int index) const;
    float get_grouped_reverb_decay_time(int index) const;

    // Number of completed raytracing passes (OnReverbUpdated callbacks), so tests can wait for fresh results after changing the scene
    int get_raytrace_count() const
    {
        return raytrace_count;
    }

    bool get_pending_shutdown() const
    {
        return pending_shutdown;
    }

    void set_pending_shutdown(bool value)
    {
        pending_shutdown = value;

        if (world)
            vaWorldSetPendingShutdown(world, value);
    }

    bool get_rendering_enabled() const
    {
        return rendering_enabled;
    }

    void set_rendering_enabled(bool value)
    {
        rendering_enabled = value;

        if (world)
            va_godot::error_if_debug_window_missing(vaWorldSetRenderingEnabled(world, value));
    }

    float get_visualisation_scale() const
    {
        return visualisation_scale;
    }

    void set_visualisation_scale(float value)
    {
        visualisation_scale = value;

        if (world)
            vaWorldSetVisualisationScale(world, value);
    }

    bool get_sync_viewport() const
    {
        return sync_viewport;
    }

    void set_sync_viewport(bool value)
    {
        sync_viewport = value;
    }

    Vector3 get_position() const
    {
        return Node3D::get_position();
    }
    void set_position(const Vector3 &value);

    Vector3 get_bounds_size() const
    {
        return bounds_size;
    }
    void set_bounds_size(Vector3 value);

    // The bounds' minimum corner in the SDK during play, which differs from this node's position while bounds_follow is Listener
    Vector3 get_bounds_position() const;

    // Game-thread box test against the bounds, edges included like the SDK's own test. See VAEmitter::is_outside_bounds for the clamp and emitters_outside_the_world_are_muffled rules
    bool is_within_bounds(const Vector3 &position) const;

    int get_bounds_follow() const
    {
        return bounds_follow;
    }
    void set_bounds_follow(int value);

    float get_bounds_update_distance() const
    {
        return bounds_update_distance;
    }
    void set_bounds_update_distance(float value);

    Color get_bounds_color() const
    {
        return bounds_color;
    }
    void set_bounds_color(Color value);

    String get_world_name() const
    {
        return world_name;
    }
    void set_world_name(const String &value);

    float get_epsilon() const
    {
        return epsilon;
    }
    void set_epsilon(float value);

    uint32_t get_render_layers() const
    {
        return render_layers;
    }
    void set_render_layers(uint32_t value);

    uint32_t get_collision_layers() const
    {
        return collision_layers;
    }
    void set_collision_layers(uint32_t value);

    int get_maximum_grouped_reverb_count() const
    {
        return maximum_grouped_reverb_count;
    }
    void set_maximum_grouped_reverb_count(int value);

    float get_meters_per_unit() const
    {
        return meters_per_unit;
    }
    void set_meters_per_unit(float value);

    float get_speed_of_sound() const
    {
        return speed_of_sound;
    }
    void set_speed_of_sound(float value);

    float get_master_volume() const
    {
        return master_volume;
    }
    void set_master_volume(float value);

    int get_distance_model() const
    {
        return distance_model;
    }
    void set_distance_model(int value);

    float get_doppler_scale() const
    {
        return doppler_scale;
    }
    void set_doppler_scale(float value);

    bool get_reverb_only() const
    {
        return reverb_only;
    }
    void set_reverb_only(bool value);

    float get_humidity() const
    {
        return humidity;
    }
    void set_humidity(float value);

    float get_temperature() const
    {
        return temperature;
    }
    void set_temperature(float value);

    float get_pressure() const
    {
        return pressure;
    }
    void set_pressure(float value);

    float get_reference_frequency_lf() const
    {
        return reference_frequency_lf;
    }
    void set_reference_frequency_lf(float value);

    float get_reference_frequency_hf() const
    {
        return reference_frequency_hf;
    }
    void set_reference_frequency_hf(float value);

    // If true, unclamped sources outside the bounds are fully muffled and stopped: one that doesn't loop isn't started there, and loops and streams play again once back inside. If false, they play unmuffled with no reverb
    bool get_emitters_outside_the_world_are_muffled() const
    {
        return emitters_outside_the_world_are_muffled;
    }
    void set_emitters_outside_the_world_are_muffled(bool value);

    bool get_occlusion_rays_lose_energy_from_world_bounds() const
    {
        return occlusion_rays_lose_energy_from_world_bounds;
    }
    void set_occlusion_rays_lose_energy_from_world_bounds(bool value);

    int get_maximum_concurrency_level() const
    {
        return maximum_concurrency_level;
    }
    void set_maximum_concurrency_level(int value);

    int get_work_item_count() const
    {
        return work_item_count;
    }
    void set_work_item_count(int value);

    double get_main_thread_time() const;
    double get_preparation_time() const;
    double get_raytracing_time() const;
    double get_analysis_time() const;

private:
    Vector3 bounds_size = Vector3(200, 100, 200);

    enum BoundsFollow
    {
        BOUNDS_FOLLOW_NONE,
        BOUNDS_FOLLOW_LISTENER,
    };

    int bounds_follow = BOUNDS_FOLLOW_NONE;
    float bounds_update_distance = 25.0f;

    // The position last pushed to the SDK, and the listener it was centred on
    Vector3 bounds_position;
    va_godot::VAEmitter *bounds_listener = nullptr;

    // Where bounds_follow wants the bounds' minimum corner. Following a listener while there is none leaves the bounds where they are
    Vector3 get_bounds_target() const;
    void place_bounds();
    void follow_bounds();

    // With bounds_follow Listener, the listener can move just under bounds_update_distance along one axis before the bounds recentre, so each half of the box must be at least that wide
    Vector3 clamp_bounds_size(Vector3 size) const;
    void reclamp_bounds_size();

    Color bounds_color = Color(0.0f, 0.0f, 0.0f, 0.25f);
    // Empty means the node's own name is used
    String world_name;
    void apply_world_name();
    float epsilon = 0.01f;
    // A node only inherits a cascading material if its visual render layer / body collision layer is in these masks. A node with its own material is always included. 0xFFFFF = all 20 layers.
    uint32_t render_layers = 0xFFFFF;
    uint32_t collision_layers = 0xFFFFF;
    int maximum_grouped_reverb_count = 3;
    float meters_per_unit = 1.0f;
    float speed_of_sound = 343.0f;
    float master_volume = 1.0f;
    int distance_model = static_cast<int>(VADistanceModel::InverseClamped);
    float doppler_scale = 1.0f;
    bool reverb_only = false;
    float humidity = 0.1f;
    float temperature = 26.0f;
    float pressure = 101325.0f;
    float reference_frequency_lf = 300.0f;
    float reference_frequency_hf = 4000.0f;
    bool emitters_outside_the_world_are_muffled = true;
    bool occlusion_rays_lose_energy_from_world_bounds = false;
    int maximum_concurrency_level = 0;
    int work_item_count = 128;
};

} // namespace va_godot
