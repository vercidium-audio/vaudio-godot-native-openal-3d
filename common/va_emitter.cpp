// AI-created

#include "va_emitter.h"

#include <godot_cpp/classes/scene_tree.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/callable_method_pointer.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

#include "va_conversions.h"
#include "va_engine_util.h"
#include "va_listener.h"
#include "va_world.h"
#include "va_world_lookup.h"

#include <unordered_map>

namespace va_godot
{

// Handles whose node left the tree while removal was still pending, mapped to the VAWorld that destroys them once OnRemoved fires. Main thread only.
static std::unordered_map<::VAEmitter *, VAWorld *> orphaned_handles;

static void destroy_handle(::VAEmitter *handle);

void VAEmitter::_bind_methods()
{
    ClassDB::bind_method(D_METHOD("get_raytrace_once"), &VAEmitter::get_raytrace_once);
    ClassDB::bind_method(D_METHOD("set_raytrace_once", "value"), &VAEmitter::set_raytrace_once);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "raytrace_once"), "set_raytrace_once", "get_raytrace_once");

    // Read-only SDK forwards and ambient filter stats (listener only) - not ADD_PROPERTY'd, called directly from GDScript like methods.
    ClassDB::bind_method(D_METHOD("get_va_position"), &VAEmitter::get_va_position);
    ClassDB::bind_method(D_METHOD("get_within_world_bounds"), &VAEmitter::get_within_world_bounds);
    ClassDB::bind_method(D_METHOD("is_raytraced"), &VAEmitter::is_raytraced);
    ClassDB::bind_method(D_METHOD("is_ambient_occlusion_enabled"), &VAEmitter::is_ambient_occlusion_enabled);
    ClassDB::bind_method(D_METHOD("is_ambient_permeation_enabled"), &VAEmitter::is_ambient_permeation_enabled);
    ClassDB::bind_method(D_METHOD("is_ready_to_play"), &VAEmitter::is_ready_to_play);
    ClassDB::bind_method(D_METHOD("is_outside_bounds"), &VAEmitter::is_outside_bounds);
    ClassDB::bind_method(D_METHOD("is_silenced_by_bounds"), &VAEmitter::is_silenced_by_bounds);
    ClassDB::bind_method(D_METHOD("get_grouped_reverb_index"), &VAEmitter::get_grouped_reverb_index);
    ClassDB::bind_method(D_METHOD("get_reverb_debug_info"), &VAEmitter::get_reverb_debug_info);

    ClassDB::bind_method(D_METHOD("is_ambient_filter_ready"), &VAEmitter::is_ambient_filter_ready);
    ClassDB::bind_method(D_METHOD("get_ambient_filter_gain_lf"), &VAEmitter::get_ambient_filter_gain_lf);
    ClassDB::bind_method(D_METHOD("get_ambient_filter_gain_hf"), &VAEmitter::get_ambient_filter_gain_hf);

    // Direct port of VAEmitterProperties.cs groups (Reverb/Muffling/Ambience/Visualisation/Advanced).
    ADD_GROUP("Reverb", "");

    ClassDB::bind_method(D_METHOD("get_reverb_ray_count"), &VAEmitter::get_reverb_ray_count);
    ClassDB::bind_method(D_METHOD("set_reverb_ray_count", "value"), &VAEmitter::set_reverb_ray_count);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "reverb_ray_count"), "set_reverb_ray_count", "get_reverb_ray_count");

    ClassDB::bind_method(D_METHOD("get_reverb_bounce_count"), &VAEmitter::get_reverb_bounce_count);
    ClassDB::bind_method(D_METHOD("set_reverb_bounce_count", "value"), &VAEmitter::set_reverb_bounce_count);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "reverb_bounce_count"), "set_reverb_bounce_count", "get_reverb_bounce_count");

    ClassDB::bind_method(D_METHOD("get_reverb_energy_cap"), &VAEmitter::get_reverb_energy_cap);
    ClassDB::bind_method(D_METHOD("set_reverb_energy_cap", "value"), &VAEmitter::set_reverb_energy_cap);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "reverb_energy_cap", PROPERTY_HINT_RANGE, "0.001,1.0"), "set_reverb_energy_cap", "get_reverb_energy_cap");

    ClassDB::bind_method(D_METHOD("get_minimum_reverb_energy"), &VAEmitter::get_minimum_reverb_energy);
    ClassDB::bind_method(D_METHOD("set_minimum_reverb_energy", "value"), &VAEmitter::set_minimum_reverb_energy);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "minimum_reverb_energy", PROPERTY_HINT_RANGE, "0.0,1.0,0.001"), "set_minimum_reverb_energy", "get_minimum_reverb_energy");

    ClassDB::bind_method(D_METHOD("get_max_volume"), &VAEmitter::get_max_volume);
    ClassDB::bind_method(D_METHOD("set_max_volume", "value"), &VAEmitter::set_max_volume);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "max_volume", PROPERTY_HINT_RANGE, "0.0,1.0"), "set_max_volume", "get_max_volume");

    ClassDB::bind_method(D_METHOD("get_max_echogram_time"), &VAEmitter::get_max_echogram_time);
    ClassDB::bind_method(D_METHOD("set_max_echogram_time", "value"), &VAEmitter::set_max_echogram_time);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "max_echogram_time"), "set_max_echogram_time", "get_max_echogram_time");

    ClassDB::bind_method(D_METHOD("get_echogram_granularity"), &VAEmitter::get_echogram_granularity);
    ClassDB::bind_method(D_METHOD("set_echogram_granularity", "value"), &VAEmitter::set_echogram_granularity);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "echogram_granularity"), "set_echogram_granularity", "get_echogram_granularity");

    ClassDB::bind_method(D_METHOD("get_affects_grouped_reverb"), &VAEmitter::get_affects_grouped_reverb);
    ClassDB::bind_method(D_METHOD("set_affects_grouped_reverb", "value"), &VAEmitter::set_affects_grouped_reverb);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "affects_grouped_reverb"), "set_affects_grouped_reverb", "get_affects_grouped_reverb");

    ClassDB::bind_method(D_METHOD("get_keep_reverb_tail_alive"), &VAEmitter::get_keep_reverb_tail_alive);
    ClassDB::bind_method(D_METHOD("set_keep_reverb_tail_alive", "value"), &VAEmitter::set_keep_reverb_tail_alive);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "keep_reverb_tail_alive"), "set_keep_reverb_tail_alive", "get_keep_reverb_tail_alive");

    ClassDB::bind_method(D_METHOD("get_has_relative_reverb"), &VAEmitter::get_has_relative_reverb);
    ClassDB::bind_method(D_METHOD("set_has_relative_reverb", "value"), &VAEmitter::set_has_relative_reverb);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "has_relative_reverb"), "set_has_relative_reverb", "get_has_relative_reverb");

    ClassDB::bind_method(D_METHOD("get_use_listener_reverb"), &VAEmitter::get_use_listener_reverb);
    ClassDB::bind_method(D_METHOD("set_use_listener_reverb", "value"), &VAEmitter::set_use_listener_reverb);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "use_listener_reverb"), "set_use_listener_reverb", "get_use_listener_reverb");

    ClassDB::bind_method(D_METHOD("get_relative_reverb_inner_threshold"), &VAEmitter::get_relative_reverb_inner_threshold);
    ClassDB::bind_method(D_METHOD("set_relative_reverb_inner_threshold", "value"), &VAEmitter::set_relative_reverb_inner_threshold);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "relative_reverb_inner_threshold", PROPERTY_HINT_RANGE, "0.0,1.0"), "set_relative_reverb_inner_threshold", "get_relative_reverb_inner_threshold");

    ClassDB::bind_method(D_METHOD("get_relative_reverb_outer_threshold"), &VAEmitter::get_relative_reverb_outer_threshold);
    ClassDB::bind_method(D_METHOD("set_relative_reverb_outer_threshold", "value"), &VAEmitter::set_relative_reverb_outer_threshold);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "relative_reverb_outer_threshold", PROPERTY_HINT_RANGE, "0.0,1.0"), "set_relative_reverb_outer_threshold", "get_relative_reverb_outer_threshold");

    ADD_GROUP("Muffling", "");

    ClassDB::bind_method(D_METHOD("get_occlusion_ray_count"), &VAEmitter::get_occlusion_ray_count);
    ClassDB::bind_method(D_METHOD("set_occlusion_ray_count", "value"), &VAEmitter::set_occlusion_ray_count);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "occlusion_ray_count"), "set_occlusion_ray_count", "get_occlusion_ray_count");

    ClassDB::bind_method(D_METHOD("get_occlusion_bounce_count"), &VAEmitter::get_occlusion_bounce_count);
    ClassDB::bind_method(D_METHOD("set_occlusion_bounce_count", "value"), &VAEmitter::set_occlusion_bounce_count);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "occlusion_bounce_count"), "set_occlusion_bounce_count", "get_occlusion_bounce_count");

    ClassDB::bind_method(D_METHOD("get_occlusion_energy_cap"), &VAEmitter::get_occlusion_energy_cap);
    ClassDB::bind_method(D_METHOD("set_occlusion_energy_cap", "value"), &VAEmitter::set_occlusion_energy_cap);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "occlusion_energy_cap", PROPERTY_HINT_RANGE, "0.0,1.0,0.001,or_greater"), "set_occlusion_energy_cap", "get_occlusion_energy_cap");

    ClassDB::bind_method(D_METHOD("get_minimum_occlusion_energy"), &VAEmitter::get_minimum_occlusion_energy);
    ClassDB::bind_method(D_METHOD("set_minimum_occlusion_energy", "value"), &VAEmitter::set_minimum_occlusion_energy);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "minimum_occlusion_energy", PROPERTY_HINT_RANGE, "0.0,1.0,0.001"), "set_minimum_occlusion_energy", "get_minimum_occlusion_energy");

    ClassDB::bind_method(D_METHOD("get_permeation_ray_count"), &VAEmitter::get_permeation_ray_count);
    ClassDB::bind_method(D_METHOD("set_permeation_ray_count", "value"), &VAEmitter::set_permeation_ray_count);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "permeation_ray_count"), "set_permeation_ray_count", "get_permeation_ray_count");

    ClassDB::bind_method(D_METHOD("get_permeation_bounce_count"), &VAEmitter::get_permeation_bounce_count);
    ClassDB::bind_method(D_METHOD("set_permeation_bounce_count", "value"), &VAEmitter::set_permeation_bounce_count);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "permeation_bounce_count"), "set_permeation_bounce_count", "get_permeation_bounce_count");

    ClassDB::bind_method(D_METHOD("get_permeation_energy_cap"), &VAEmitter::get_permeation_energy_cap);
    ClassDB::bind_method(D_METHOD("set_permeation_energy_cap", "value"), &VAEmitter::set_permeation_energy_cap);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "permeation_energy_cap", PROPERTY_HINT_RANGE, "0.0,1.0,0.001,or_greater"), "set_permeation_energy_cap", "get_permeation_energy_cap");

    ClassDB::bind_method(D_METHOD("get_minimum_permeation_energy"), &VAEmitter::get_minimum_permeation_energy);
    ClassDB::bind_method(D_METHOD("set_minimum_permeation_energy", "value"), &VAEmitter::set_minimum_permeation_energy);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "minimum_permeation_energy", PROPERTY_HINT_RANGE, "0.0,1.0,0.001"), "set_minimum_permeation_energy", "get_minimum_permeation_energy");

    ADD_GROUP("Ambience", "");

    ClassDB::bind_method(D_METHOD("get_ambient_occlusion_ray_count"), &VAEmitter::get_ambient_occlusion_ray_count);
    ClassDB::bind_method(D_METHOD("set_ambient_occlusion_ray_count", "value"), &VAEmitter::set_ambient_occlusion_ray_count);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "ambient_occlusion_ray_count"), "set_ambient_occlusion_ray_count", "get_ambient_occlusion_ray_count");

    ClassDB::bind_method(D_METHOD("get_ambient_occlusion_bounce_count"), &VAEmitter::get_ambient_occlusion_bounce_count);
    ClassDB::bind_method(D_METHOD("set_ambient_occlusion_bounce_count", "value"), &VAEmitter::set_ambient_occlusion_bounce_count);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "ambient_occlusion_bounce_count"), "set_ambient_occlusion_bounce_count", "get_ambient_occlusion_bounce_count");

    ClassDB::bind_method(D_METHOD("get_ambient_occlusion_energy_cap"), &VAEmitter::get_ambient_occlusion_energy_cap);
    ClassDB::bind_method(D_METHOD("set_ambient_occlusion_energy_cap", "value"), &VAEmitter::set_ambient_occlusion_energy_cap);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "ambient_occlusion_energy_cap", PROPERTY_HINT_RANGE, "0.0,1.0,0.001,or_greater"), "set_ambient_occlusion_energy_cap", "get_ambient_occlusion_energy_cap");

    ClassDB::bind_method(D_METHOD("get_minimum_ambient_occlusion_energy"), &VAEmitter::get_minimum_ambient_occlusion_energy);
    ClassDB::bind_method(D_METHOD("set_minimum_ambient_occlusion_energy", "value"), &VAEmitter::set_minimum_ambient_occlusion_energy);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "minimum_ambient_occlusion_energy", PROPERTY_HINT_RANGE, "0.0,1.0,0.001"), "set_minimum_ambient_occlusion_energy", "get_minimum_ambient_occlusion_energy");

    ClassDB::bind_method(D_METHOD("get_ambient_permeation_ray_count"), &VAEmitter::get_ambient_permeation_ray_count);
    ClassDB::bind_method(D_METHOD("set_ambient_permeation_ray_count", "value"), &VAEmitter::set_ambient_permeation_ray_count);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "ambient_permeation_ray_count"), "set_ambient_permeation_ray_count", "get_ambient_permeation_ray_count");

    ClassDB::bind_method(D_METHOD("get_ambient_permeation_bounce_count"), &VAEmitter::get_ambient_permeation_bounce_count);
    ClassDB::bind_method(D_METHOD("set_ambient_permeation_bounce_count", "value"), &VAEmitter::set_ambient_permeation_bounce_count);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "ambient_permeation_bounce_count"), "set_ambient_permeation_bounce_count", "get_ambient_permeation_bounce_count");

    ClassDB::bind_method(D_METHOD("get_ambient_permeation_energy_cap"), &VAEmitter::get_ambient_permeation_energy_cap);
    ClassDB::bind_method(D_METHOD("set_ambient_permeation_energy_cap", "value"), &VAEmitter::set_ambient_permeation_energy_cap);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "ambient_permeation_energy_cap", PROPERTY_HINT_RANGE, "0.0,1.0,0.001,or_greater"), "set_ambient_permeation_energy_cap", "get_ambient_permeation_energy_cap");

    ClassDB::bind_method(D_METHOD("get_minimum_ambient_permeation_energy"), &VAEmitter::get_minimum_ambient_permeation_energy);
    ClassDB::bind_method(D_METHOD("set_minimum_ambient_permeation_energy", "value"), &VAEmitter::set_minimum_ambient_permeation_energy);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "minimum_ambient_permeation_energy", PROPERTY_HINT_RANGE, "0.0,1.0,0.001"), "set_minimum_ambient_permeation_energy", "get_minimum_ambient_permeation_energy");

    ADD_GROUP("Clustering", "");

    ClassDB::bind_method(D_METHOD("get_clustering_enabled"), &VAEmitter::get_clustering_enabled);
    ClassDB::bind_method(D_METHOD("set_clustering_enabled", "value"), &VAEmitter::set_clustering_enabled);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "clustering_enabled"), "set_clustering_enabled", "get_clustering_enabled");

    ClassDB::bind_method(D_METHOD("get_clustering_distance"), &VAEmitter::get_clustering_distance);
    ClassDB::bind_method(D_METHOD("set_clustering_distance", "value"), &VAEmitter::set_clustering_distance);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "clustering_distance", PROPERTY_HINT_RANGE, "0.01,100.0,0.01,or_greater"), "set_clustering_distance", "get_clustering_distance");

    ClassDB::bind_method(D_METHOD("get_target_clustering_enabled"), &VAEmitter::get_target_clustering_enabled);
    ClassDB::bind_method(D_METHOD("set_target_clustering_enabled", "value"), &VAEmitter::set_target_clustering_enabled);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "target_clustering_enabled"), "set_target_clustering_enabled", "get_target_clustering_enabled");

    ClassDB::bind_method(D_METHOD("get_target_clustering_distance"), &VAEmitter::get_target_clustering_distance);
    ClassDB::bind_method(D_METHOD("set_target_clustering_distance", "value"), &VAEmitter::set_target_clustering_distance);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "target_clustering_distance", PROPERTY_HINT_RANGE, "0.01,100.0,0.01,or_greater"), "set_target_clustering_distance", "get_target_clustering_distance");

    ADD_GROUP("Advanced", "");

    ClassDB::bind_method(D_METHOD("get_type"), &VAEmitter::get_type);
    ClassDB::bind_method(D_METHOD("set_type", "value"), &VAEmitter::set_type);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "type"), "set_type", "get_type");

    ClassDB::bind_method(D_METHOD("get_trail_refresh_count"), &VAEmitter::get_trail_refresh_count);
    ClassDB::bind_method(D_METHOD("set_trail_refresh_count", "value"), &VAEmitter::set_trail_refresh_count);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "trail_refresh_count"), "set_trail_refresh_count", "get_trail_refresh_count");

    ClassDB::bind_method(D_METHOD("get_refresh_distance_threshold"), &VAEmitter::get_refresh_distance_threshold);
    ClassDB::bind_method(D_METHOD("set_refresh_distance_threshold", "value"), &VAEmitter::set_refresh_distance_threshold);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "refresh_distance_threshold"), "set_refresh_distance_threshold", "get_refresh_distance_threshold");

    ClassDB::bind_method(D_METHOD("get_scattering_seed"), &VAEmitter::get_scattering_seed);
    ClassDB::bind_method(D_METHOD("set_scattering_seed", "value"), &VAEmitter::set_scattering_seed);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "scattering_seed"), "set_scattering_seed", "get_scattering_seed");

    ClassDB::bind_method(D_METHOD("get_clamp_position"), &VAEmitter::get_clamp_position);
    ClassDB::bind_method(D_METHOD("set_clamp_position", "value"), &VAEmitter::set_clamp_position);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "clamp_position"), "set_clamp_position", "get_clamp_position");

    ADD_GROUP("Debug Rendering", "");

    ClassDB::bind_method(D_METHOD("get_random_trail_color"), &VAEmitter::get_random_trail_color);
    ClassDB::bind_method(D_METHOD("set_random_trail_color", "value"), &VAEmitter::set_random_trail_color);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "random_trail_color"), "set_random_trail_color", "get_random_trail_color");

    ClassDB::bind_method(D_METHOD("get_trail_color"), &VAEmitter::get_trail_color);
    ClassDB::bind_method(D_METHOD("set_trail_color", "value"), &VAEmitter::set_trail_color);
    ADD_PROPERTY(PropertyInfo(Variant::COLOR, "trail_color"), "set_trail_color", "get_trail_color");

    ClassDB::bind_method(D_METHOD("get_reverb_color"), &VAEmitter::get_reverb_color);
    ClassDB::bind_method(D_METHOD("set_reverb_color", "value"), &VAEmitter::set_reverb_color);
    ADD_PROPERTY(PropertyInfo(Variant::COLOR, "reverb_color"), "set_reverb_color", "get_reverb_color");

    ClassDB::bind_method(D_METHOD("get_occlusion_color"), &VAEmitter::get_occlusion_color);
    ClassDB::bind_method(D_METHOD("set_occlusion_color", "value"), &VAEmitter::set_occlusion_color);
    ADD_PROPERTY(PropertyInfo(Variant::COLOR, "occlusion_color"), "set_occlusion_color", "get_occlusion_color");

    ClassDB::bind_method(D_METHOD("get_permeation_color"), &VAEmitter::get_permeation_color);
    ClassDB::bind_method(D_METHOD("set_permeation_color", "value"), &VAEmitter::set_permeation_color);
    ADD_PROPERTY(PropertyInfo(Variant::COLOR, "permeation_color"), "set_permeation_color", "get_permeation_color");

    ClassDB::bind_method(D_METHOD("get_ambient_permeation_color"), &VAEmitter::get_ambient_permeation_color);
    ClassDB::bind_method(D_METHOD("set_ambient_permeation_color", "value"), &VAEmitter::set_ambient_permeation_color);
    ADD_PROPERTY(PropertyInfo(Variant::COLOR, "ambient_permeation_color"), "set_ambient_permeation_color", "get_ambient_permeation_color");
}

// Occlusion/permeation rays are only cast by the listener, so their thresholds and target clustering are only customisable there
void VAEmitter::_validate_property(PropertyInfo &p_property) const
{
    if (Object::cast_to<VAListener>(this))
        return;

    if (p_property.name == StringName("minimum_occlusion_energy") ||
        p_property.name == StringName("minimum_permeation_energy") ||
        p_property.name == StringName("target_clustering_enabled") ||
        p_property.name == StringName("target_clustering_distance"))
    {
        p_property.usage = PROPERTY_USAGE_NO_EDITOR;
    }
}

VAEmitter::VAEmitter()
{
    scattering_seed = (int)(UtilityFunctions::randi() & 0x7fffffff); // Random scattering seed for every emitter
}

VAEmitter::~VAEmitter()
{
}

bool VAEmitter::get_raytrace_once() const
{
    return raytrace_once;
}

void VAEmitter::set_raytrace_once(bool value)
{
    raytrace_once = value;
}

void VAEmitter::_enter_tree()
{
    if (IS_EDITOR_HINT())
    {
        return;
    }

    VAWorld *found = find_va_world(this);

    if (!found)
    {
        // No VAWorld anywhere in the tree yet - stay dormant and retry on every future node addition instead of erroring out permanently, see retry_find_va_world.
        waiting_for_world = true;
        get_tree()->connect("node_added", callable_mp(this, &VAEmitter::retry_find_va_world));
        return;
    }

    on_va_world_found(found);
}

void VAEmitter::on_va_world_found(VAWorld *world)
{
    if (detach_pending)
    {
        // Re-entered the same VAWorld before the end of the frame (e.g. a reparent), so keep the handle
        if (world->get_instance_id() == va_world_id)
        {
            detach_pending = false;
            return;
        }

        release_from_world();
    }

    va_world = world;
    va_world_id = world->get_instance_id();

    attach_to_world();
}

void VAEmitter::defer_release()
{
    detach_pending = true;
    callable_mp(this, &VAEmitter::release_if_pending).call_deferred();
}

void VAEmitter::release_if_pending()
{
    if (detach_pending)
        release_from_world();
}

void VAEmitter::release_from_world()
{
    detach_pending = false;

    if (ObjectDB::get_instance(va_world_id))
    {
        detach_from_world();

        // A raytrace_once emitter may have started its own removal earlier and still be waiting on its reverb tail
        if (emitter)
            release_emitter();
    }
    else if (emitter)
    {
        // The VAWorld was freed first (e.g. a scene change), and vaWorldDestroy unlinked this handle from it
        teardown_visualisation();
        destroy_handle(emitter);
        emitter = nullptr;
    }

    va_world = nullptr;
    va_world_id = 0;
}

void VAEmitter::_notification(int p_what)
{
    // Freed before the end of the frame it left the tree in
    if (p_what == NOTIFICATION_PREDELETE && detach_pending)
        release_from_world();
}

void VAEmitter::attach_to_world()
{
    create_emitter();
}

void VAEmitter::detach_from_world()
{
    va_world->unregister_pending_target(this);

    if (emitter)
        release_emitter();
}

void VAEmitter::release_emitter()
{
    teardown_visualisation();

    remove_emitter();

    // Removal is still pending (reverb tail, or removed from within a callback), so this node may be freed or create a new handle before OnRemoved fires. Hand the handle to VAWorld so the callback never reaches this node.
    if (emitter)
    {
        orphaned_handles[emitter] = va_world;
        vaEmitterSetUserData(emitter, nullptr);
        emitter = nullptr;
    }
}

void VAEmitter::_exit_tree()
{
    if (waiting_for_world)
    {
        // Disconnect the "node_added" callback
        if (get_tree() && get_tree()->is_connected("node_added", callable_mp(this, &VAEmitter::retry_find_va_world)))
        {
            get_tree()->disconnect("node_added", callable_mp(this, &VAEmitter::retry_find_va_world));
        }

        waiting_for_world = false;

        VA_WARN(
            "'", get_name(),
            "' left the tree without ever finding a VAWorld - no emitter was created for it. Make sure this node's scene was added under a VAWorld while it was in the tree.");
    }

    if (!va_world || detach_pending)
        return;

    // A reparent re-enters the tree straight away, so keep the handle until the end of the frame in case it comes back to the same VAWorld. A raytrace_once handle that has started its removal can't be reused, and a listener hands the shared handle over to the next listener straight away
    if (is_queued_for_deletion() || raytrace_once_removed || is_main_listener())
        release_from_world();
    else
        defer_release();
}

// Re-attempts find_va_world each time a node is added anywhere in the tree; once a VAWorld becomes reachable, disconnects and initialises normally via on_va_world_found().
void VAEmitter::retry_find_va_world(Node *node)
{
    VAWorld *found = find_va_world(this);

    if (!found)
    {
        return;
    }

    get_tree()->disconnect("node_added", callable_mp(this, &VAEmitter::retry_find_va_world));
    waiting_for_world = false;

    on_va_world_found(found);
}

void VAEmitter::create_emitter()
{
    emitter = vaEmitterCreate();
    raytrace_once_removed = false;
    vaEmitterSetUserData(emitter, this);
    vaEmitterSetName(emitter, String(get_name()).utf8().get_data());
    vaEmitterSetPosition(emitter, ToVAudio(get_global_position()));

    vaEmitterSetOnRaytracingCompleteCallback(emitter, &VAEmitter::on_raytracing_complete_trampoline);
    vaEmitterSetOnRaytracedByAnotherEmitterCallback(emitter, &VAEmitter::on_raytraced_by_another_emitter_trampoline);
    vaEmitterSetOnRemovedCallback(emitter, &VAEmitter::on_removed_trampoline);

    // Matches VAWorld.cs's CreateEmitter: the listener additionally gets HasRelativeReverb=true, a grouped-reverb-only concern harmless to set now.
    if (is_main_listener())
    {
        vaEmitterSetHasRelativeReverb(emitter, true);

        // Without either of these, the listener never casts rays toward VASource targets, so sources are never muffled - easy to miss since nothing else fails.
        if (occlusion_ray_count == 0 && permeation_ray_count == 0)
        {
            VA_WARN(
                "Main listener '", get_name(),
                "' has occlusion_ray_count and permeation_ray_count both set to 0 - "
                "sources will never be muffled. Set one or both to enable muffling.");
        }
    }

    apply_properties_to_handle();

    va_world->register_emitter(this, is_main_listener());

    // A visualisation that entered the tree while this emitter had no handle
    initialize_visualisation();
}

void VAEmitter::apply_properties_to_handle()
{
    vaEmitterSetReverbRayCount(emitter, reverb_ray_count);
    vaEmitterSetReverbBounceCount(emitter, reverb_bounce_count);
    vaEmitterSetReverbEnergyCap(emitter, reverb_energy_cap);
    vaEmitterSetMinimumReverbEnergy(emitter, minimum_reverb_energy);
    vaEmitterSetMaxVolume(emitter, max_volume);
    vaEmitterSetMaxEchogramTime(emitter, max_echogram_time);
    vaEmitterSetEchogramGranularity(emitter, echogram_granularity);
    vaEmitterSetAffectsGroupedReverb(emitter, affects_grouped_reverb);
    vaEmitterSetKeepReverbTailAlive(emitter, keep_reverb_tail_alive);
    vaEmitterSetHasRelativeReverb(emitter, has_relative_reverb);
    vaEmitterSetRelativeReverbInnerThreshold(emitter, relative_reverb_inner_threshold);
    vaEmitterSetRelativeReverbOuterThreshold(emitter, relative_reverb_outer_threshold);

    vaEmitterSetOcclusionRayCount(emitter, occlusion_ray_count);
    vaEmitterSetOcclusionBounceCount(emitter, occlusion_bounce_count);
    vaEmitterSetOcclusionEnergyCap(emitter, occlusion_energy_cap);
    vaEmitterSetMinimumOcclusionEnergy(emitter, minimum_occlusion_energy);
    vaEmitterSetPermeationRayCount(emitter, permeation_ray_count);
    vaEmitterSetPermeationBounceCount(emitter, permeation_bounce_count);
    vaEmitterSetPermeationEnergyCap(emitter, permeation_energy_cap);
    vaEmitterSetMinimumPermeationEnergy(emitter, minimum_permeation_energy);

    vaEmitterSetAmbientOcclusionRayCount(emitter, ambient_occlusion_ray_count);
    vaEmitterSetAmbientOcclusionBounceCount(emitter, ambient_occlusion_bounce_count);
    vaEmitterSetAmbientOcclusionEnergyCap(emitter, ambient_occlusion_energy_cap);
    vaEmitterSetMinimumAmbientOcclusionEnergy(emitter, minimum_ambient_occlusion_energy);
    vaEmitterSetAmbientPermeationRayCount(emitter, ambient_permeation_ray_count);
    vaEmitterSetAmbientPermeationBounceCount(emitter, ambient_permeation_bounce_count);
    vaEmitterSetAmbientPermeationEnergyCap(emitter, ambient_permeation_energy_cap);
    vaEmitterSetMinimumAmbientPermeationEnergy(emitter, minimum_ambient_permeation_energy);

    vaEmitterSetClusteringEnabled(emitter, clustering_enabled);
    vaEmitterSetClusteringDistance(emitter, clustering_distance);
    vaEmitterSetTargetClusteringEnabled(emitter, target_clustering_enabled);
    vaEmitterSetTargetClusteringDistance(emitter, target_clustering_distance);

    vaEmitterSetType(emitter, type);
    vaEmitterSetTrailRefreshCount(emitter, trail_refresh_count);
    vaEmitterSetRefreshDistanceThreshold(emitter, refresh_distance_threshold);
    vaEmitterSetScatteringSeed(emitter, scattering_seed);
    vaEmitterSetClampPosition(emitter, clamp_position);

    vaEmitterSetRandomTrailColor(emitter, random_trail_color);
    vaEmitterSetTrailColor(emitter, ToVAudio(trail_color));
    vaEmitterSetReverbColor(emitter, ToVAudio(reverb_color));
    vaEmitterSetOcclusionColor(emitter, ToVAudio(occlusion_color));
    vaEmitterSetPermeationColor(emitter, ToVAudio(permeation_color));
    vaEmitterSetAmbientPermeationColor(emitter, ToVAudio(ambient_permeation_color));
}

void VAEmitter::remove_emitter()
{
    // vaWorldRemoveEmitter detaches the emitter and, once any pending reverb tail finishes, invokes OnRemoved (-> on_emitter_removed,
    // which defers destruction to VAWorld). Doesn't null `emitter` here either, matching VAEmitter.cs, since the SDK doesn't destroy synchronously.
    VAResult result = vaWorldRemoveEmitter(va_world->get_handle(), emitter);

    // VA_PENDING_REMOVAL just means the reverb tail hasn't finished yet - OnRemoved will still fire once it has. Not an error.
    if (result != VA_SUCCESS && result != VA_PENDING_REMOVAL)
    {
        VA_ERROR(
            "VAEmitter::remove_emitter failed for '", get_name(),
            "' (VAResult=", VAResultToString(result), ")");
    }
}

bool VAEmitter::is_raytraced() const
{
    return emitter && !vaEmitterGetInitialising(emitter);
}

bool VAEmitter::has_listener_results(bool wait_for_own_reverb) const
{
    if (!emitter || !va_world)
        return false;

    VAEmitter *listener = va_world->get_listener();

    if (!listener || listener == this)
        return false;

    // A raytrace-once emitter has left the listener's targets and holds its last muffling
    if (!raytrace_once_removed && vaEmitterHasRaytracedTarget(listener->get_handle(), emitter) != VA_TRUE)
        return false;

    // Its grouped reverb slot, and so its reverb effect, isn't known until it casts its own reverb rays
    return !(wait_for_own_reverb && vaEmitterGetAffectsGroupedReverb(emitter) && is_waiting_for_reverb());
}

bool VAEmitter::is_waiting_for_reverb() const
{
    return emitter && vaEmitterGetReverbEnabled(emitter) && vaEmitterGetReverb(emitter) == nullptr;
}

bool VAEmitter::is_waiting_for_listener_reverb() const
{
    return use_listener_reverb && !(vaEmitterGetAffectsGroupedReverb(emitter) && vaEmitterGetGroupedReverbIndex(emitter) >= 0) && !va_world->is_listener_reverb_ready();
}

bool VAEmitter::is_ready_to_play() const
{
    if (!is_raytraced())
        return false;

    bool inside_bounds = !is_outside_bounds();
    return has_listener_results(inside_bounds) && !(inside_bounds && is_waiting_for_listener_reverb());
}

bool VAEmitter::has_listener_results() const
{
    return has_listener_results(true);
}

bool VAEmitter::is_outside_bounds() const
{
    return va_world && !clamp_position && !va_world->is_within_bounds(get_global_position());
}

bool VAEmitter::is_silenced_by_bounds() const
{
    return va_world && va_world->get_emitters_outside_the_world_are_muffled() && is_outside_bounds();
}

int VAEmitter::get_grouped_reverb_index() const
{
    return vaEmitterGetGroupedReverbIndex(emitter);
}

// get_va_position() is dimension-specific (Vector2 vs Vector3) - defined in each repo's own src/va_emitter.cpp.

bool VAEmitter::get_within_world_bounds() const
{
    return vaEmitterGetWithinWorldBounds(emitter);
}

Dictionary VAEmitter::get_reverb_debug_info() const
{
    Dictionary info;

    if (!emitter)
        return info;

    VAReverb *reverb = vaEmitterGetReverb(emitter);

    if (!reverb)
        return info;

    info["outside_percent"] = reverb->outsidePercent;
    info["returned_percent"] = reverb->returnedPercent;
    info["material_absorption"] = reverb->materialAbsorption;
    info["material_absorption_lf"] = reverb->materialAbsorptionLF;
    info["material_absorption_hf"] = reverb->materialAbsorptionHF;
    info["material_roughness"] = reverb->materialRoughness;
    info["decay_time_lf"] = reverb->decayTimeLF;
    info["decay_time_hf"] = reverb->decayTimeHF;
    info["reflections_delay"] = reverb->reflectionsDelay;
    info["density"] = reverb->density;
    info["diffusion"] = reverb->diffusion;
    info["gain_lf"] = reverb->gainLF;
    info["gain_hf"] = reverb->gainHF;
    info["gain"] = reverb->gain;
    info["decay_time"] = reverb->decayTime;
    info["decay_lf_ratio"] = reverb->decayLFRatio;
    info["decay_hf_ratio"] = reverb->decayHFRatio;
    info["reflections_gain"] = reverb->reflectionsGain;
    info["late_reverb_gain"] = reverb->lateReverbGain;
    info["late_reverb_delay"] = reverb->lateReverbDelay;
    info["echo_time"] = reverb->echoTime;
    info["echo_depth"] = reverb->echoDepth;
    info["modulation_time"] = reverb->modulationTime;
    info["modulation_depth"] = reverb->modulationDepth;
    info["air_absorption_gain_hf"] = reverb->airAbsorptionGainHF;
    info["hf_reference"] = reverb->hfReference;
    info["lf_reference"] = reverb->lfReference;
    info["room_rolloff_factor"] = reverb->roomRolloffFactor;
    info["decay_hf_limit"] = (bool)reverb->decayHFLimit;

    return info;
}

void VAEmitter::add_target(VAEmitter *target)
{
    if (!vaEmitterGetOcclusionEnabled(emitter) && !vaEmitterGetPermeationEnabled(emitter))
    {
        VA_ERROR(
            "VAListener '", get_name(),
            "' cannot determine how muffled other sounds are. Please increase its occlusion or permeation ray counts and try again.");

        return;
    }


    VAResult result = vaEmitterAddTarget(emitter, target->get_handle());

    switch (result)
    {
        case VA_SUCCESS:
        case VA_ALREADY_EXISTS:
            // Matches VAEmitter.cs's AddTarget, which treats re-adding an existing target as a no-op rather than an error.
            break;

        case VA_NOT_ADDED_TO_WORLD:
            VA_ERROR(
                "VAEmitter::add_target failed for '", get_name(),
                "' -> '", target->get_name(), "': target has not been added to the same VAWorld as this emitter.");
            break;

        case VA_FEATURE_DISABLED:
            VA_ERROR(
                "VAEmitter::add_target failed for '", get_name(),
                "' -> '", target->get_name(), "': this emitter casts neither occlusion nor permeation rays, "
                "so it cannot have targets. Set occlusion_ray_count or permeation_ray_count above 0 first.");
            break;

        default:
            VA_ERROR(
                "VAEmitter::add_target failed for '", get_name(),
                "' -> '", target->get_name(), "' (VAResult=", VAResultToString(result), ")");
            break;
    }
}

bool VAEmitter::has_raytraced_target(VAEmitter *target) const
{
    return vaEmitterHasRaytracedTarget(emitter, target->get_handle()) == VA_TRUE;
}

VALowPassFilter VAEmitter::get_target_filter(VAEmitter *target) const
{
    VALowPassFilter *filter = nullptr;
    VAResult result = vaEmitterGetTargetFilter(emitter, target->get_handle(), &filter);

    if (result != VA_SUCCESS)
    {
        VA_ERROR_RESULT(result, "Failed to get the target filter for '", target->get_name(), "'");

        VALowPassFilter unmuffled = {};
        unmuffled.gainLF = 1.0f;
        unmuffled.gainHF = 1.0f;
        return unmuffled;
    }

    return *filter;
}

void VAEmitter::_process(double delta)
{
    if (!emitter)
    {
        return;
    }

    vaEmitterSetPosition(emitter, ToVAudio(get_global_position()));

    if (is_raytraced())
    {
        apply_raytracing_results();
    }

    if (use_listener_reverb && va_world)
    {
        va_world->warn_if_listener_casts_no_reverb_rays(this, warned_no_listener_reverb);
    }

    // Once ready, cast rays no more. A parent VARaytracedSource processes before this node, so it has already played. A sound started outside the bounds keeps going until it's raytraced inside and has reverb
    if (raytrace_once && !raytrace_once_removed && has_listener_results())
    {
        raytrace_once_removed = true;

        // The listener stops raytracing it too, so its muffling is held at this result, even while its reverb tail keeps it in the world
        vaEmitterRemoveTarget(va_world->get_listener()->get_handle(), emitter);
        remove_emitter();
    }
}

// VAEmitter.cs's ApplyRaytracingResults port: resolves which reverb slot this emitter uses (even for the listener itself), then for
// non-listener emitters only, updates the muffling filter from the listener's perspective (how muffled this emitter sounds to the listener).
void VAEmitter::apply_raytracing_results()
{
    reverb_effect = va_world->get_reverb_effect(emitter);

    VAEmitter *listener = va_world->get_listener();
    if (!listener)
    {
        return;
    }

    if (this == listener)
    {
        // VAWorldReverb.cs's OnReverbUpdated ambientFilter update, moved onto the listener it actually describes - only its own ambient filter is meaningful.
        VALowPassFilter *ambient_filter = vaEmitterGetAmbientFilter(emitter);

        if (ambient_filter)
        {
            ambient_filter_gain_lf = ambient_filter->gainLF;
            ambient_filter_gain_hf = ambient_filter->gainHF;
            ambient_filter_ready = true;
        }
    }

    if (this != listener && listener->has_raytraced_target(this))
    {
        VALowPassFilter vaudio_filter = listener->get_target_filter(this);
        muffling_gain_lf = vaudio_filter.gainLF;
        muffling_gain_hf = vaudio_filter.gainHF;
    }
}

void VAEmitter::on_raytraced_by_another_emitter(::VAEmitter *other)
{
    apply_raytracing_results();
}

static void destroy_handle(::VAEmitter *handle)
{
    VAResult result = vaEmitterDestroy(handle);

    if (result != VA_SUCCESS)
        VA_ERROR("Failed to destroy a removed emitter (VAResult=", VAResultToString(result), ")");
}

void VAEmitter::on_emitter_removed(::VAEmitter *handle)
{
    // The SDK only invokes OnRemoved once the raytracing threads no longer read the emitter, so it's safe to free now
    destroy_handle(handle);

    // Only clear it if it's still this node's handle
    if (emitter == handle)
    {
        emitter = nullptr;
        teardown_visualisation();
    }
}

void VAEmitter::on_raytracing_complete_trampoline(::VAEmitter *emitter)
{
    // No VAEmitter-level behaviour needed yet - nothing in this native port currently subscribes to this callback.
}

void VAEmitter::on_raytraced_by_another_emitter_trampoline(::VAEmitter *source, ::VAEmitter *target)
{
    // Registered on (and invoked as a method of) target - the emitter being raytraced, i.e. "this", matching world_emitters.c's target->onRaytracedByAnotherEmitter(source, target).
    VAEmitter *self = static_cast<VAEmitter *>(vaEmitterGetUserData(target));

    if (self)
    {
        self->on_raytraced_by_another_emitter(source);
    }
}

void VAEmitter::on_removed_trampoline(::VAEmitter *emitter)
{
    VAEmitter *self = static_cast<VAEmitter *>(vaEmitterGetUserData(emitter));

    if (self)
    {
        self->on_emitter_removed(emitter);
        return;
    }

    auto it = orphaned_handles.find(emitter);

    if (it != orphaned_handles.end())
    {
        orphaned_handles.erase(it);
        destroy_handle(emitter);
    }
}

void VAEmitter::destroy_orphaned_handles(VAWorld *world)
{
    for (auto it = orphaned_handles.begin(); it != orphaned_handles.end();)
    {
        if (it->second == world)
        {
            destroy_handle(it->first);
            it = orphaned_handles.erase(it);
        }
        else
            ++it;
    }
}

// Exported tuning-knob getter/setter bodies - direct port of VAEmitterProperties.cs, including its Math.Max(0, value) clamps.

int VAEmitter::get_reverb_ray_count() const
{
    return reverb_ray_count;
}

void VAEmitter::set_reverb_ray_count(int value)
{
    reverb_ray_count = MAX(0, value);

    if (emitter)
    {
        vaEmitterSetReverbRayCount(emitter, reverb_ray_count);
    }
}

int VAEmitter::get_reverb_bounce_count() const
{
    return reverb_bounce_count;
}

void VAEmitter::set_reverb_bounce_count(int value)
{
    reverb_bounce_count = MAX(0, value);

    if (emitter)
    {
        vaEmitterSetReverbBounceCount(emitter, reverb_bounce_count);
    }
}

float VAEmitter::get_reverb_energy_cap() const
{
    return reverb_energy_cap;
}

void VAEmitter::set_reverb_energy_cap(float value)
{
    reverb_energy_cap = value;

    if (emitter)
    {
        vaEmitterSetReverbEnergyCap(emitter, reverb_energy_cap);
    }
}

float VAEmitter::get_minimum_reverb_energy() const
{
    return minimum_reverb_energy;
}

void VAEmitter::set_minimum_reverb_energy(float value)
{
    minimum_reverb_energy = CLAMP(value, 0.0f, 1.0f);

    if (emitter)
    {
        vaEmitterSetMinimumReverbEnergy(emitter, minimum_reverb_energy);
    }
}

float VAEmitter::get_max_volume() const
{
    return max_volume;
}

void VAEmitter::set_max_volume(float value)
{
    max_volume = value;

    if (emitter)
    {
        vaEmitterSetMaxVolume(emitter, max_volume);
    }
}

int VAEmitter::get_max_echogram_time() const
{
    return max_echogram_time;
}

void VAEmitter::set_max_echogram_time(int value)
{
    max_echogram_time = MAX(0, value);

    if (emitter)
    {
        vaEmitterSetMaxEchogramTime(emitter, max_echogram_time);
    }
}

int VAEmitter::get_echogram_granularity() const
{
    return echogram_granularity;
}

void VAEmitter::set_echogram_granularity(int value)
{
    echogram_granularity = MAX(0, value);

    if (emitter)
    {
        vaEmitterSetEchogramGranularity(emitter, echogram_granularity);
    }
}

bool VAEmitter::get_affects_grouped_reverb() const
{
    return affects_grouped_reverb;
}

void VAEmitter::set_affects_grouped_reverb(bool value)
{
    affects_grouped_reverb = value;

    if (emitter)
    {
        vaEmitterSetAffectsGroupedReverb(emitter, affects_grouped_reverb);
    }
}

bool VAEmitter::get_keep_reverb_tail_alive() const
{
    return keep_reverb_tail_alive;
}

void VAEmitter::set_keep_reverb_tail_alive(bool value)
{
    keep_reverb_tail_alive = value;

    if (emitter)
    {
        vaEmitterSetKeepReverbTailAlive(emitter, keep_reverb_tail_alive);
    }
}

bool VAEmitter::get_has_relative_reverb() const
{
    return has_relative_reverb;
}

void VAEmitter::set_has_relative_reverb(bool value)
{
    has_relative_reverb = value;

    if (emitter)
    {
        vaEmitterSetHasRelativeReverb(emitter, has_relative_reverb);
    }
}

float VAEmitter::get_relative_reverb_inner_threshold() const
{
    return relative_reverb_inner_threshold;
}

void VAEmitter::set_relative_reverb_inner_threshold(float value)
{
    relative_reverb_inner_threshold = value;

    if (emitter)
    {
        vaEmitterSetRelativeReverbInnerThreshold(emitter, relative_reverb_inner_threshold);
    }
}

float VAEmitter::get_relative_reverb_outer_threshold() const
{
    return relative_reverb_outer_threshold;
}

void VAEmitter::set_relative_reverb_outer_threshold(float value)
{
    relative_reverb_outer_threshold = value;

    if (emitter)
    {
        vaEmitterSetRelativeReverbOuterThreshold(emitter, relative_reverb_outer_threshold);
    }
}

bool VAEmitter::get_use_listener_reverb() const
{
    return use_listener_reverb;
}

void VAEmitter::set_use_listener_reverb(bool value)
{
    use_listener_reverb = value;
}

int VAEmitter::get_occlusion_ray_count() const
{
    return occlusion_ray_count;
}

void VAEmitter::set_occlusion_ray_count(int value)
{
    occlusion_ray_count = MAX(0, value);

    if (emitter)
    {
        vaEmitterSetOcclusionRayCount(emitter, occlusion_ray_count);
    }
}

int VAEmitter::get_occlusion_bounce_count() const
{
    return occlusion_bounce_count;
}

void VAEmitter::set_occlusion_bounce_count(int value)
{
    occlusion_bounce_count = MAX(0, value);

    if (emitter)
    {
        vaEmitterSetOcclusionBounceCount(emitter, occlusion_bounce_count);
    }
}

float VAEmitter::get_occlusion_energy_cap() const
{
    return occlusion_energy_cap;
}

void VAEmitter::set_occlusion_energy_cap(float value)
{
    occlusion_energy_cap = MAX(0.0f, value);

    if (emitter)
    {
        vaEmitterSetOcclusionEnergyCap(emitter, occlusion_energy_cap);
    }
}

float VAEmitter::get_minimum_occlusion_energy() const
{
    return minimum_occlusion_energy;
}

void VAEmitter::set_minimum_occlusion_energy(float value)
{
    minimum_occlusion_energy = CLAMP(value, 0.0f, 1.0f);

    if (emitter)
    {
        vaEmitterSetMinimumOcclusionEnergy(emitter, minimum_occlusion_energy);
    }
}

int VAEmitter::get_permeation_ray_count() const
{
    return permeation_ray_count;
}

void VAEmitter::set_permeation_ray_count(int value)
{
    permeation_ray_count = MAX(0, value);

    if (emitter)
    {
        vaEmitterSetPermeationRayCount(emitter, permeation_ray_count);
    }
}

int VAEmitter::get_permeation_bounce_count() const
{
    return permeation_bounce_count;
}

void VAEmitter::set_permeation_bounce_count(int value)
{
    permeation_bounce_count = MAX(0, value);

    if (emitter)
    {
        vaEmitterSetPermeationBounceCount(emitter, permeation_bounce_count);
    }
}

float VAEmitter::get_permeation_energy_cap() const
{
    return permeation_energy_cap;
}

void VAEmitter::set_permeation_energy_cap(float value)
{
    permeation_energy_cap = MAX(0.0f, value);

    if (emitter)
    {
        vaEmitterSetPermeationEnergyCap(emitter, permeation_energy_cap);
    }
}

float VAEmitter::get_minimum_permeation_energy() const
{
    return minimum_permeation_energy;
}

void VAEmitter::set_minimum_permeation_energy(float value)
{
    minimum_permeation_energy = CLAMP(value, 0.0f, 1.0f);

    if (emitter)
    {
        vaEmitterSetMinimumPermeationEnergy(emitter, minimum_permeation_energy);
    }
}

int VAEmitter::get_ambient_occlusion_ray_count() const
{
    return ambient_occlusion_ray_count;
}

void VAEmitter::set_ambient_occlusion_ray_count(int value)
{
    ambient_occlusion_ray_count = MAX(0, value);

    if (emitter)
    {
        vaEmitterSetAmbientOcclusionRayCount(emitter, ambient_occlusion_ray_count);
    }
}

int VAEmitter::get_ambient_occlusion_bounce_count() const
{
    return ambient_occlusion_bounce_count;
}

void VAEmitter::set_ambient_occlusion_bounce_count(int value)
{
    ambient_occlusion_bounce_count = MAX(0, value);

    if (emitter)
    {
        vaEmitterSetAmbientOcclusionBounceCount(emitter, ambient_occlusion_bounce_count);
    }
}

float VAEmitter::get_ambient_occlusion_energy_cap() const
{
    return ambient_occlusion_energy_cap;
}

void VAEmitter::set_ambient_occlusion_energy_cap(float value)
{
    ambient_occlusion_energy_cap = MAX(0.0f, value);

    if (emitter)
    {
        vaEmitterSetAmbientOcclusionEnergyCap(emitter, ambient_occlusion_energy_cap);
    }
}

float VAEmitter::get_minimum_ambient_occlusion_energy() const
{
    return minimum_ambient_occlusion_energy;
}

void VAEmitter::set_minimum_ambient_occlusion_energy(float value)
{
    minimum_ambient_occlusion_energy = CLAMP(value, 0.0f, 1.0f);

    if (emitter)
    {
        vaEmitterSetMinimumAmbientOcclusionEnergy(emitter, minimum_ambient_occlusion_energy);
    }
}

int VAEmitter::get_ambient_permeation_ray_count() const
{
    return ambient_permeation_ray_count;
}

void VAEmitter::set_ambient_permeation_ray_count(int value)
{
    ambient_permeation_ray_count = MAX(0, value);

    if (emitter)
        vaEmitterSetAmbientPermeationRayCount(emitter, ambient_permeation_ray_count);
}

int VAEmitter::get_ambient_permeation_bounce_count() const
{
    return ambient_permeation_bounce_count;
}

void VAEmitter::set_ambient_permeation_bounce_count(int value)
{
    ambient_permeation_bounce_count = MAX(0, value);

    if (emitter)
    {
        vaEmitterSetAmbientPermeationBounceCount(emitter, ambient_permeation_bounce_count);
    }
}

float VAEmitter::get_ambient_permeation_energy_cap() const
{
    return ambient_permeation_energy_cap;
}

void VAEmitter::set_ambient_permeation_energy_cap(float value)
{
    ambient_permeation_energy_cap = MAX(0.0f, value);

    if (emitter)
    {
        vaEmitterSetAmbientPermeationEnergyCap(emitter, ambient_permeation_energy_cap);
    }
}

float VAEmitter::get_minimum_ambient_permeation_energy() const
{
    return minimum_ambient_permeation_energy;
}

void VAEmitter::set_minimum_ambient_permeation_energy(float value)
{
    minimum_ambient_permeation_energy = CLAMP(value, 0.0f, 1.0f);

    if (emitter)
    {
        vaEmitterSetMinimumAmbientPermeationEnergy(emitter, minimum_ambient_permeation_energy);
    }
}

bool VAEmitter::get_clustering_enabled() const
{
    return clustering_enabled;
}

void VAEmitter::set_clustering_enabled(bool value)
{
    clustering_enabled = value;

    if (emitter)
        vaEmitterSetClusteringEnabled(emitter, clustering_enabled);
}

float VAEmitter::get_clustering_distance() const
{
    return clustering_distance;
}

void VAEmitter::set_clustering_distance(float value)
{
    clustering_distance = MAX(0.01f, value);

    if (emitter)
        vaEmitterSetClusteringDistance(emitter, clustering_distance);
}

bool VAEmitter::get_target_clustering_enabled() const
{
    return target_clustering_enabled;
}

void VAEmitter::set_target_clustering_enabled(bool value)
{
    target_clustering_enabled = value;

    if (emitter)
        vaEmitterSetTargetClusteringEnabled(emitter, target_clustering_enabled);
}

float VAEmitter::get_target_clustering_distance() const
{
    return target_clustering_distance;
}

void VAEmitter::set_target_clustering_distance(float value)
{
    target_clustering_distance = MAX(0.01f, value);

    if (emitter)
        vaEmitterSetTargetClusteringDistance(emitter, target_clustering_distance);
}

int VAEmitter::get_type() const
{
    return type;
}

void VAEmitter::set_type(int value)
{
    type = value;

    if (emitter)
    {
        vaEmitterSetType(emitter, type);
    }
}

int VAEmitter::get_trail_refresh_count() const
{
    return trail_refresh_count;
}

void VAEmitter::set_trail_refresh_count(int value)
{
    trail_refresh_count = value;

    if (emitter)
    {
        vaEmitterSetTrailRefreshCount(emitter, trail_refresh_count);
    }
}

bool VAEmitter::_set(const StringName &p_name, const Variant &p_value)
{
    if (p_name == StringName("refresh_ray_count"))
    {
        set_trail_refresh_count(p_value);
        return true;
    }

    return false;
}

float VAEmitter::get_refresh_distance_threshold() const
{
    return refresh_distance_threshold;
}

void VAEmitter::set_refresh_distance_threshold(float value)
{
    refresh_distance_threshold = value;

    if (emitter)
    {
        vaEmitterSetRefreshDistanceThreshold(emitter, refresh_distance_threshold);
    }
}

int VAEmitter::get_scattering_seed() const
{
    return scattering_seed;
}

void VAEmitter::set_scattering_seed(int value)
{
    scattering_seed = value;

    if (emitter)
    {
        vaEmitterSetScatteringSeed(emitter, scattering_seed);
    }
}

bool VAEmitter::get_clamp_position() const
{
    return clamp_position;
}

void VAEmitter::set_clamp_position(bool value)
{
    clamp_position = value;

    if (emitter)
    {
        vaEmitterSetClampPosition(emitter, clamp_position);
    }
}

bool VAEmitter::get_random_trail_color() const
{
    return random_trail_color;
}

void VAEmitter::set_random_trail_color(bool value)
{
    random_trail_color = value;

    if (emitter)
    {
        vaEmitterSetRandomTrailColor(emitter, random_trail_color);
    }
}

Color VAEmitter::get_trail_color() const
{
    return trail_color;
}

void VAEmitter::set_trail_color(const Color &value)
{
    trail_color = value;

    if (emitter)
    {
        vaEmitterSetTrailColor(emitter, ToVAudio(trail_color));
    }
}

Color VAEmitter::get_reverb_color() const
{
    return reverb_color;
}

void VAEmitter::set_reverb_color(const Color &value)
{
    reverb_color = value;

    if (emitter)
    {
        vaEmitterSetReverbColor(emitter, ToVAudio(reverb_color));
    }
}

Color VAEmitter::get_occlusion_color() const
{
    return occlusion_color;
}

void VAEmitter::set_occlusion_color(const Color &value)
{
    occlusion_color = value;

    if (emitter)
    {
        vaEmitterSetOcclusionColor(emitter, ToVAudio(occlusion_color));
    }
}

Color VAEmitter::get_permeation_color() const
{
    return permeation_color;
}

void VAEmitter::set_permeation_color(const Color &value)
{
    permeation_color = value;

    if (emitter)
    {
        vaEmitterSetPermeationColor(emitter, ToVAudio(permeation_color));
    }
}

Color VAEmitter::get_ambient_permeation_color() const
{
    return ambient_permeation_color;
}

void VAEmitter::set_ambient_permeation_color(const Color &value)
{
    ambient_permeation_color = value;

    if (emitter)
    {
        vaEmitterSetAmbientPermeationColor(emitter, ToVAudio(ambient_permeation_color));
    }
}

} // namespace va_godot
