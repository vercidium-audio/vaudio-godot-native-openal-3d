// AI-created

#include "fmod_library.h"

#include <godot_cpp/classes/dir_access.hpp>
#include <godot_cpp/classes/engine.hpp>
#include <godot_cpp/classes/file_access.hpp>
#include <godot_cpp/classes/os.hpp>
#include <godot_cpp/classes/project_settings.hpp>
#include <godot_cpp/variant/packed_byte_array.hpp>

#include "backend/va_dynamic_library.h"
#include "fmod_api.h"

#include <string>

using namespace godot;

// The FMOD Engine 2.03 Linux library's SONAME, which libfmod.so links to
#define VA_FMOD_LINUX_SONAME "libfmod.so.15"
#define VA_FMOD_LOGGING_LINUX_SONAME "libfmodL.so.15"

// The names another FMOD integration may have loaded it under, the logging build included
#ifdef _WIN32
static const char *const LOADED_NAMES[] = { "fmod.dll", "fmodL.dll" };
#elif defined(__APPLE__)
static const char *const LOADED_NAMES[] = { "libfmod.dylib", "libfmodL.dylib" };
#else
static const char *const LOADED_NAMES[] = { "libfmod.so", VA_FMOD_LINUX_SONAME, "libfmodL.so", VA_FMOD_LOGGING_LINUX_SONAME };
#endif

static va_dynamic_library fmod_library_handle = nullptr;

// UTF-8, since a static godot::String can't be constructed before the extension is initialised
static std::string loaded_from_utf8;

PackedStringArray FMODLibrary::file_names(const String &os)
{
    if (os == "windows")
        return { "fmod.dll" };
    if (os == "linux")
        return { "libfmod.so", VA_FMOD_LINUX_SONAME };
    if (os == "macos")
        return { "libfmod.dylib" };

    return {};
}

// FMOD's api/core/lib subfolder for an architecture. Its macOS library is universal, with no subfolders
static String arch_folder(const String &os, const String &arch)
{
    if (os == "windows")
        return arch == "x86_64" ? "x64" : arch == "arm64" ? "arm64" : arch == "x86_32" ? "x86" : "";
    if (os == "linux")
        return arch == "x86_64" ? "x86_64" : arch == "arm64" ? "arm64" : arch == "x86_32" ? "x86" : arch == "arm32" ? "arm" : "";

    return String();
}

PackedStringArray FMODLibrary::folder_paths(const String &folder, const String &os)
{
    PackedStringArray paths;

    for (const String &name : file_names(os))
        paths.push_back(folder.path_join(name));

    return paths;
}

PackedStringArray FMODLibrary::setting_paths(const String &setting, const String &os, const String &arch)
{
    if (setting.is_empty())
        return {};

    String path = ProjectSettings::get_singleton()->globalize_path(setting);

    if (!DirAccess::dir_exists_absolute(path))
        return { path };

    PackedStringArray paths;
    String sub = arch_folder(os, arch);

    if (!sub.is_empty())
        paths.append_array(folder_paths(path.path_join(sub), os));

    paths.append_array(folder_paths(path, os));
    return paths;
}

String FMODLibrary::binary_arch(const String &path)
{
    Ref<FileAccess> file = FileAccess::open(path, FileAccess::READ);

    if (file.is_null() || file->get_length() < 64)
        return String();

    PackedByteArray head = file->get_buffer(64);

    // PE: the machine field follows the "PE\0\0" signature e_lfanew points at
    if (head[0] == 'M' && head[1] == 'Z')
    {
        file->seek(head.decode_u32(0x3C));

        if (file->get_32() != 0x00004550)
            return String();

        switch (file->get_16())
        {
        case 0x8664:
            return "x86_64";
        case 0xAA64:
            return "arm64";
        case 0x014C:
            return "x86_32";
        }

        return String();
    }

    // ELF: e_machine
    if (head[0] == 0x7F && head[1] == 'E' && head[2] == 'L' && head[3] == 'F')
    {
        switch (head.decode_u16(18))
        {
        case 0x3E:
            return "x86_64";
        case 0xB7:
            return "arm64";
        case 0x03:
            return "x86_32";
        case 0x28:
            return "arm32";
        }
    }

    return String();
}

static PackedStringArray candidate_paths(const String &library_path_setting)
{
    String os = OS::get_singleton()->get_name().to_lower();
    PackedStringArray paths;

    // The project folder, when running from the editor or `godot --path`
    if (!OS::get_singleton()->has_feature("template"))
        paths.append_array(FMODLibrary::folder_paths(ProjectSettings::get_singleton()->globalize_path("res://"), os));

    paths.append_array(FMODLibrary::folder_paths(OS::get_singleton()->get_executable_path().get_base_dir(), os));
    paths.append_array(FMODLibrary::setting_paths(library_path_setting, os, Engine::get_singleton()->get_architecture_name()));
    return paths;
}

// Another FMOD integration (or an earlier call) already loaded it, so share that runtime
static va_dynamic_library find_loaded()
{
    for (const char *name : LOADED_NAMES)
    {
        if (va_dynamic_library loaded = va_find_loaded_library(name))
            return loaded;
    }

    return nullptr;
}

static bool resolve_functions(va_dynamic_library from, const String &loaded_from, String &out_error)
{
    FMODApi api;
    PackedStringArray missing;

#define VA_FMOD_RESOLVE(name) \
    api.name = reinterpret_cast<decltype(api.name)>(va_library_symbol(from, #name)); \
    if (!api.name) \
        missing.push_back(#name);

    VA_FMOD_FUNCTIONS(VA_FMOD_RESOLVE)
#undef VA_FMOD_RESOLVE

    if (!missing.is_empty())
    {
        out_error = "The FMOD library loaded from " + loaded_from + " is missing " + String(", ").join(missing) + ". Use an FMOD Engine 2.03.x library";
        return false;
    }

    va_fmod = api;
    return true;
}

String FMODLibrary::load(const String &library_path_setting, String &out_error)
{
    if (fmod_library_handle)
        return String::utf8(loaded_from_utf8.c_str());

    // LOADED_NAMES starts with this platform's main name
    const char *library_name = LOADED_NAMES[0];
    String loaded_from;
    va_dynamic_library found = find_loaded();

    if (found)
        loaded_from = "the already loaded module";

    PackedStringArray searched;

    if (!found)
    {
        for (const String &path : candidate_paths(library_path_setting))
        {
            searched.push_back(path);

            if (FileAccess::file_exists(path) && (found = va_open_library(path.utf8().get_data())))
            {
                loaded_from = path;
                break;
            }
        }
    }

    // The OS search (PATH etc.)
    if (!found && (found = va_open_library(library_name)))
        loaded_from = String("the system search path (") + library_name + ")";

    if (!found)
    {
        out_error = String("Failed to load the FMOD library ") + library_name + ", so the FMOD backend can't play audio. FMOD isn't shipped with vaudio: copy " + library_name + " from the FMOD Engine (FMOD Studio API) 2.03.x install into the project folder or beside the game's executable, or set audio/vaudio/fmod_library_path. Searched: " + String(", ").join(searched);
        return String();
    }

    if (!resolve_functions(found, loaded_from, out_error))
        return String();

    fmod_library_handle = found;
    loaded_from_utf8 = loaded_from.utf8().get_data();
    return loaded_from;
}
