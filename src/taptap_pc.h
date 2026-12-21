#ifndef TAPTAP_PC_H
#define TAPTAP_PC_H

#include <godot_cpp/classes/node.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/string.hpp>
#include <atomic>

#include "taptap_api.h"
#include "taptap_cloudsave.h"
#include "taptap_compliance.h"
#include "taptap_achievement.h"

namespace godot {

class TapTapPC : public Node {
	GDCLASS(TapTapPC, Node)

private:
	static TapTapPC *singleton;
	bool initialized = false;
	std::atomic<int64_t> req_seq{ 1 };

	int64_t _next_req_id();
	void _register_all_callbacks();
	void _unregister_all_callbacks();

	static void T_CALLTYPE _sdk_callback(TapEventID event_id, void *data);
	void _handle_event(TapEventID event_id, void *data);

protected:
	static void _bind_methods();

public:
	static TapTapPC *get_singleton();

	TapTapPC();
	~TapTapPC();

	bool check_restart(const String &client_id);
	int init_sdk(const String &client_id, const String &client_public_key);
	void shutdown();
	void run_callbacks();

	int login(const String &scopes = "public_profile");
	String get_open_id();

	bool is_game_owned();
	bool is_dlc_owned(const String &dlc_id);
	bool show_dlc_store(const String &dlc_id);

	int load_cloud_save_list();
	int create_cloud_save(const String &name, const String &summary, const String &extra,
			int playtime, const String &data_file_path, const String &cover_file_path);
	int update_cloud_save(const String &uuid, const String &name, const String &summary,
			const String &extra, int playtime, const String &data_file_path, const String &cover_file_path);
	int load_cloud_save_data(const String &uuid, const String &file_id);
	int delete_cloud_save(const String &uuid);

	int enable_anti_addiction();
	int ensure_real_name();

	int unlock_achievement(const String &achievement_id);
	int increment_achievement(const String &achievement_id, int steps);
	int show_achievements();
};

} // namespace godot

#endif // TAPTAP_PC_H
