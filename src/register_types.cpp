#include "register_types.h"
#include "taptap_pc.h"

#include <gdextension_interface.h>
#include <godot_cpp/classes/engine.hpp>
#include <godot_cpp/core/defs.hpp>
#include <godot_cpp/godot.hpp>

using namespace godot;

static TapTapPC *g_taptap_pc_singleton = nullptr;

void initialize_taptap_pc_module(ModuleInitializationLevel p_level) {
	if (p_level != MODULE_INITIALIZATION_LEVEL_SCENE) {
		return;
	}
	GDREGISTER_CLASS(TapTapPC);
	g_taptap_pc_singleton = memnew(TapTapPC);
	Engine::get_singleton()->register_singleton("TapTapPC", g_taptap_pc_singleton);
}

void uninitialize_taptap_pc_module(ModuleInitializationLevel p_level) {
	if (p_level != MODULE_INITIALIZATION_LEVEL_SCENE) {
		return;
	}
	TapTapPC *inst = TapTapPC::get_singleton();
	if (Engine::get_singleton()->has_singleton("TapTapPC")) {
		Engine::get_singleton()->unregister_singleton("TapTapPC");
	}
	// TapTapManager 会把 TapTapPC 挂进 SceneTree，退出时 SceneTree 可能已先行析构它；
	// 仅在它仍存活且不在树上时才手动 memdelete，彻底避免退出时 Double Free。
	if (inst != nullptr && inst == g_taptap_pc_singleton && !inst->is_inside_tree()) {
		memdelete(inst);
	}
	g_taptap_pc_singleton = nullptr;
}

extern "C" {
GDExtensionBool GDE_EXPORT taptap_pc_library_init(
		GDExtensionInterfaceGetProcAddress p_get_proc_address,
		const GDExtensionClassLibraryPtr p_library,
		GDExtensionInitialization *r_initialization) {
	godot::GDExtensionBinding::InitObject init_obj(p_get_proc_address, p_library, r_initialization);
	init_obj.register_initializer(initialize_taptap_pc_module);
	init_obj.register_terminator(uninitialize_taptap_pc_module);
	init_obj.set_minimum_library_initialization_level(MODULE_INITIALIZATION_LEVEL_SCENE);
	return init_obj.init();
}
}
