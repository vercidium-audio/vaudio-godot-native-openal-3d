// AI-created

#pragma once

#include <godot_cpp/variant/packed_string_array.hpp>
#include <godot_cpp/variant/string.hpp>

// Finds the user-supplied FMOD Core library and resolves va_fmod from it. FMOD isn't shipped with vaudio (licence), so the plugin loads without it
class FMODLibrary
{
public:
    // Loads once and stays loaded. Returns where FMOD was loaded from, or an empty string with the reason (listing every path searched) in out_error
    static godot::String load(const godot::String &library_path_setting, godot::String &out_error);

    // The library's file names on os ("windows", "linux" or "macos", like the export feature tags), the one exports use first. Empty for other platforms. Linux's libfmod.so is a symlink to the versioned file, which a copy may not keep
    static godot::PackedStringArray file_names(const godot::String &os);

    // The paths audio/vaudio/fmod_library_path names for os and arch (Godot's architecture names): the library itself, or the folder holding it, or FMOD's api/core/lib folder with one subfolder per architecture
    static godot::PackedStringArray setting_paths(const godot::String &setting, const godot::String &os, const godot::String &arch);

    // Every file name of os in folder
    static godot::PackedStringArray folder_paths(const godot::String &folder, const godot::String &os);

    // A Windows or Linux library's architecture (Godot's names: x86_64, arm64, x86_32, arm32), or empty when it can't tell (e.g. a universal macOS library)
    static godot::String binary_arch(const godot::String &path);
};
