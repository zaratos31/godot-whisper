#include "register_types.h"

#include "resource_loader_whisper.h"
#include "resource_whisper.h"
#include "speech_to_text.h"

#include <godot_cpp/classes/project_settings.hpp>
#include <godot_cpp/classes/resource_loader.hpp>
#include <godot_cpp/godot.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

#ifdef GODOT_WHISPER_GGML_DL
#include <ggml-backend.h>
#endif

static Ref<ResourceFormatLoaderWhisper> whisper_loader;

void register_setting(
		const String &p_name,
		const Variant &p_value,
		PropertyHint p_hint,
		const String &p_hint_string) {
	ProjectSettings *project_settings = ProjectSettings::get_singleton();

	if (!project_settings->has_setting(p_name)) {
		project_settings->set(p_name, p_value);
	}

	Dictionary property_info;
	property_info["name"] = p_name;
	property_info["type"] = p_value.get_type();
	property_info["hint"] = p_hint;
	property_info["hint_string"] = p_hint_string;

	project_settings->add_property_info(property_info);
	project_settings->set_initial_value(p_name, p_value);
}

void whisper_callback(enum ggml_log_level level, const char *text, void *user_data) {
	switch (level) {
		case GGML_LOG_LEVEL_ERROR: {
			ERR_PRINT(text);
		} break;
		case GGML_LOG_LEVEL_WARN: {
			WARN_PRINT(text);
		} break;
		case GGML_LOG_LEVEL_INFO: {
			UtilityFunctions::print(text);
		} break;
		case GGML_LOG_LEVEL_DEBUG: {
			UtilityFunctions::print(text);
		} break;
		default:
			break;
	}
}

#ifdef GODOT_WHISPER_GGML_DL
// whisper.cpp built with GGML_BACKEND_DL: the CPU backend is a module, one per CPU level
// (ggml-cpu-x64, -sse42, -haswell, …) next to this library. ggml loads the one with the best
// score for this CPU. ggml only looks next to the executable by default, so pass our own folder
// (in the editor it is addons/godot_whisper/bin, in an exported game — next to the executable).
static void load_ggml_backends() {
	String path;
	internal::gdextension_interface_get_library_path(internal::library, path._native_ptr());
	String dir = path.get_base_dir();
	if (dir.begins_with("res://") || dir.begins_with("user://")) {
		dir = ProjectSettings::get_singleton()->globalize_path(dir);
	}
	ggml_backend_load_all_from_path(dir.utf8().get_data());
	if (ggml_backend_dev_by_type(GGML_BACKEND_DEVICE_TYPE_CPU) == nullptr) {
		ggml_backend_load_all(); // next to the executable, current directory
	}
	ggml_backend_dev_t cpu = ggml_backend_dev_by_type(GGML_BACKEND_DEVICE_TYPE_CPU);
	if (cpu == nullptr) {
		ERR_PRINT("godot_whisper: no ggml CPU backend (ggml-cpu-*) found in " + dir);
		return;
	}
	ggml_backend_reg_t reg = ggml_backend_dev_backend_reg(cpu);
	UtilityFunctions::print("godot_whisper: ggml CPU backend ", String(ggml_backend_reg_name(reg)), " from ", dir);
}
#endif

void initialize_whisper_module(ModuleInitializationLevel p_level) {
	if (p_level != MODULE_INITIALIZATION_LEVEL_SCENE) {
		return;
	}
	GDREGISTER_CLASS(SpeechToText);
	GDREGISTER_CLASS(WhisperResource);
	GDREGISTER_CLASS(ResourceFormatLoaderWhisper);
	whisper_log_set(whisper_callback, nullptr);
#ifdef GODOT_WHISPER_GGML_DL
	ggml_log_set(whisper_callback, nullptr);
	load_ggml_backends();
#endif

	whisper_loader.instantiate();
	ResourceLoader::get_singleton()->add_resource_format_loader(whisper_loader);

	// register settings
	register_setting("audio/input/transcribe/entropy_treshold", 2.8, PROPERTY_HINT_NONE, {});
	register_setting("audio/input/transcribe/freq_treshold", 200.0, PROPERTY_HINT_NONE, {});
	register_setting("audio/input/transcribe/max_tokens", 0, PROPERTY_HINT_NONE, {});
	register_setting("audio/input/transcribe/vad_treshold", 2.0, PROPERTY_HINT_NONE, {});
	register_setting("audio/input/transcribe/use_gpu", true, PROPERTY_HINT_NONE, {});
}

void uninitialize_whisper_module(ModuleInitializationLevel p_level) {
	if (p_level != MODULE_INITIALIZATION_LEVEL_SCENE) {
		return;
	}

	ResourceLoader::get_singleton()->remove_resource_format_loader(whisper_loader);
	whisper_loader.unref();
}

extern "C" {

GDExtensionBool GDE_EXPORT godot_whisper_library_init(const GDExtensionInterfaceGetProcAddress p_get_proc_address, GDExtensionClassLibraryPtr p_library, GDExtensionInitialization *r_initialization) {
	godot::GDExtensionBinding::InitObject init_obj(p_get_proc_address, p_library, r_initialization);

	init_obj.register_initializer(initialize_whisper_module);
	init_obj.register_terminator(uninitialize_whisper_module);
	init_obj.set_minimum_library_initialization_level(MODULE_INITIALIZATION_LEVEL_SCENE);

	return init_obj.init();
}
}
