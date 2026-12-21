#include "taptap_pc.h"

#include <godot_cpp/classes/json.hpp>
#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/char_string.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/utility_functions.hpp>
#include <string>

using namespace godot;

TapTapPC *TapTapPC::singleton = nullptr;

static String _cstr(const char *s) {
	return s ? String::utf8(s) : String();
}

static Dictionary _cloud_info_to_dict(const TapCloudSaveInfo *info) {
	Dictionary d;
	if (!info) {
		return d;
	}
	d["uuid"] = _cstr(info->uuid);
	d["file_id"] = _cstr(info->file_id);
	d["name"] = _cstr(info->name);
	d["summary"] = _cstr(info->summary);
	d["extra"] = _cstr(info->extra);
	d["playtime"] = (int64_t)info->playtime;
	d["created_time"] = (int64_t)info->created_time;
	d["modified_time"] = (int64_t)info->modified_time;
	d["save_size"] = (int64_t)info->save_size;
	return d;
}

static Dictionary _ach_info_to_dict(const TapAchievementInfo *info) {
	Dictionary d;
	if (!info) {
		return d;
	}
	d["id"] = _cstr(info->id);
	d["name"] = _cstr(info->name);
	d["current_steps"] = (int64_t)info->current_steps;
	d["newly_unlocked"] = info->newly_unlocked;
	return d;
}

TapTapPC *TapTapPC::get_singleton() {
	return singleton;
}

TapTapPC::TapTapPC() {
	singleton = this;
}

TapTapPC::~TapTapPC() {
	shutdown();
	if (singleton == this) {
		singleton = nullptr;
	}
}

int64_t TapTapPC::_next_req_id() {
	return req_seq.fetch_add(1);
}

void TapTapPC::_bind_methods() {
	ClassDB::bind_method(D_METHOD("check_restart", "client_id"), &TapTapPC::check_restart);
	ClassDB::bind_method(D_METHOD("init_sdk", "client_id", "client_public_key"), &TapTapPC::init_sdk);
	ClassDB::bind_method(D_METHOD("shutdown"), &TapTapPC::shutdown);
	ClassDB::bind_method(D_METHOD("run_callbacks"), &TapTapPC::run_callbacks);

	ClassDB::bind_method(D_METHOD("login", "scopes"), &TapTapPC::login, DEFVAL("public_profile"));
	ClassDB::bind_method(D_METHOD("get_open_id"), &TapTapPC::get_open_id);

	ClassDB::bind_method(D_METHOD("is_game_owned"), &TapTapPC::is_game_owned);
	ClassDB::bind_method(D_METHOD("is_dlc_owned", "dlc_id"), &TapTapPC::is_dlc_owned);
	ClassDB::bind_method(D_METHOD("show_dlc_store", "dlc_id"), &TapTapPC::show_dlc_store);

	ClassDB::bind_method(D_METHOD("load_cloud_save_list"), &TapTapPC::load_cloud_save_list);
	ClassDB::bind_method(D_METHOD("create_cloud_save", "name", "summary", "extra", "playtime", "data_file_path", "cover_file_path"), &TapTapPC::create_cloud_save);
	ClassDB::bind_method(D_METHOD("update_cloud_save", "uuid", "name", "summary", "extra", "playtime", "data_file_path", "cover_file_path"), &TapTapPC::update_cloud_save);
	ClassDB::bind_method(D_METHOD("load_cloud_save_data", "uuid", "file_id"), &TapTapPC::load_cloud_save_data);
	ClassDB::bind_method(D_METHOD("delete_cloud_save", "uuid"), &TapTapPC::delete_cloud_save);

	ClassDB::bind_method(D_METHOD("enable_anti_addiction"), &TapTapPC::enable_anti_addiction);
	ClassDB::bind_method(D_METHOD("ensure_real_name"), &TapTapPC::ensure_real_name);

	ClassDB::bind_method(D_METHOD("unlock_achievement", "achievement_id"), &TapTapPC::unlock_achievement);
	ClassDB::bind_method(D_METHOD("increment_achievement", "achievement_id", "steps"), &TapTapPC::increment_achievement);
	ClassDB::bind_method(D_METHOD("show_achievements"), &TapTapPC::show_achievements);

	ADD_SIGNAL(MethodInfo("on_sdk_initialized", PropertyInfo(Variant::INT, "result_code")));
	ADD_SIGNAL(MethodInfo("on_login_success", PropertyInfo(Variant::STRING, "user_json")));
	ADD_SIGNAL(MethodInfo("on_login_failed", PropertyInfo(Variant::STRING, "error")));
	ADD_SIGNAL(MethodInfo("on_login_canceled"));
	ADD_SIGNAL(MethodInfo("on_system_state_changed", PropertyInfo(Variant::INT, "state")));
	ADD_SIGNAL(MethodInfo("on_game_playable_changed", PropertyInfo(Variant::BOOL, "is_playable")));
	ADD_SIGNAL(MethodInfo("on_dlc_playable_changed", PropertyInfo(Variant::STRING, "dlc_id"), PropertyInfo(Variant::BOOL, "is_playable")));

	ADD_SIGNAL(MethodInfo("on_cloud_save_list", PropertyInfo(Variant::STRING, "archives_json")));
	ADD_SIGNAL(MethodInfo("on_cloud_save_created", PropertyInfo(Variant::STRING, "save_json")));
	ADD_SIGNAL(MethodInfo("on_cloud_save_updated", PropertyInfo(Variant::STRING, "save_json")));
	ADD_SIGNAL(MethodInfo("on_cloud_save_deleted", PropertyInfo(Variant::STRING, "uuid")));
	ADD_SIGNAL(MethodInfo("on_cloud_save_data", PropertyInfo(Variant::STRING, "data"), PropertyInfo(Variant::INT, "size")));

	ADD_SIGNAL(MethodInfo("on_achievement_unlocked", PropertyInfo(Variant::STRING, "achievement_json")));
	ADD_SIGNAL(MethodInfo("on_achievement_incremented", PropertyInfo(Variant::STRING, "achievement_json")));

	ADD_SIGNAL(MethodInfo("on_real_name_result", PropertyInfo(Variant::INT, "status"), PropertyInfo(Variant::STRING, "error")));
	ADD_SIGNAL(MethodInfo("on_compliance_actions", PropertyInfo(Variant::STRING, "actions_json")));
}

void TapTapPC::_register_all_callbacks() {
	TapSDK_RegisterCallback(TapEventID::SystemStateChanged, &_sdk_callback);
	TapSDK_RegisterCallback(TapEventID::AuthorizeFinished, &_sdk_callback);
	TapSDK_RegisterCallback(TapEventID::GamePlayableStatusChanged, &_sdk_callback);
	TapSDK_RegisterCallback(TapEventID::DLCPlayableStatusChanged, &_sdk_callback);

	TapSDK_RegisterCallback(TapEventID::CloudSaveList, &_sdk_callback);
	TapSDK_RegisterCallback(TapEventID::CloudSaveCreate, &_sdk_callback);
	TapSDK_RegisterCallback(TapEventID::CloudSaveUpdate, &_sdk_callback);
	TapSDK_RegisterCallback(TapEventID::CloudSaveDelete, &_sdk_callback);
	TapSDK_RegisterCallback(TapEventID::CloudSaveGetData, &_sdk_callback);

	TapSDK_RegisterCallback(TapEventID::AchievementUnlock, &_sdk_callback);
	TapSDK_RegisterCallback(TapEventID::AchievementIncrement, &_sdk_callback);

	TapSDK_RegisterCallback(TapEventID::ComplianceEnsureRealName, &_sdk_callback);
	TapSDK_RegisterCallback(TapEventID::ComplianceActionsEvent, &_sdk_callback);
}

void TapTapPC::_unregister_all_callbacks() {
	TapSDK_UnregisterCallback(TapEventID::SystemStateChanged, &_sdk_callback);
	TapSDK_UnregisterCallback(TapEventID::AuthorizeFinished, &_sdk_callback);
	TapSDK_UnregisterCallback(TapEventID::GamePlayableStatusChanged, &_sdk_callback);
	TapSDK_UnregisterCallback(TapEventID::DLCPlayableStatusChanged, &_sdk_callback);

	TapSDK_UnregisterCallback(TapEventID::CloudSaveList, &_sdk_callback);
	TapSDK_UnregisterCallback(TapEventID::CloudSaveCreate, &_sdk_callback);
	TapSDK_UnregisterCallback(TapEventID::CloudSaveUpdate, &_sdk_callback);
	TapSDK_UnregisterCallback(TapEventID::CloudSaveDelete, &_sdk_callback);
	TapSDK_UnregisterCallback(TapEventID::CloudSaveGetData, &_sdk_callback);

	TapSDK_UnregisterCallback(TapEventID::AchievementUnlock, &_sdk_callback);
	TapSDK_UnregisterCallback(TapEventID::AchievementIncrement, &_sdk_callback);

	TapSDK_UnregisterCallback(TapEventID::ComplianceEnsureRealName, &_sdk_callback);
	TapSDK_UnregisterCallback(TapEventID::ComplianceActionsEvent, &_sdk_callback);
}

void T_CALLTYPE TapTapPC::_sdk_callback(TapEventID event_id, void *data) {
	if (singleton != nullptr) {
		singleton->_handle_event(event_id, data);
	}
}

void TapTapPC::_handle_event(TapEventID event_id, void *data) {
	switch (event_id) {
		case TapEventID::SystemStateChanged: {
			if (auto *n = static_cast<TapSystemStateNotification *>(data)) {
				emit_signal("on_system_state_changed", (int)n->state);
			}
			break;
		}
		case TapEventID::AuthorizeFinished: {
			if (auto *r = static_cast<AuthorizeFinishedResponse *>(data)) {
				if (r->is_cancel) {
					emit_signal("on_login_canceled");
				} else if (r->error[0] != '\0') {
					emit_signal("on_login_failed", _cstr(r->error));
				} else {
					Dictionary d;
					d["token_type"] = _cstr(r->token_type);
					d["kid"] = _cstr(r->kid);
					d["mac_key"] = _cstr(r->mac_key);
					d["mac_algorithm"] = _cstr(r->mac_algorithm);
					d["scope"] = _cstr(r->scope);
					emit_signal("on_login_success", JSON::stringify(d));
				}
			}
			break;
		}
		case TapEventID::GamePlayableStatusChanged: {
			if (auto *r = static_cast<GamePlayableStatusChangedResponse *>(data)) {
				emit_signal("on_game_playable_changed", r->is_playable);
			}
			break;
		}
		case TapEventID::DLCPlayableStatusChanged: {
			if (auto *r = static_cast<DLCPlayableStatusChangedResponse *>(data)) {
				emit_signal("on_dlc_playable_changed", _cstr(r->dlc_id), r->is_playable);
			}
			break;
		}
		case TapEventID::CloudSaveList: {
			Array arr;
			if (auto *r = static_cast<TapCloudSaveListResponse *>(data)) {
				if (r->error == nullptr && r->saves != nullptr && r->save_count > 0) {
					for (int32_t i = 0; i < r->save_count; ++i) {
						arr.append(_cloud_info_to_dict(&r->saves[i]));
					}
				} else if (r->error != nullptr) {
					UtilityFunctions::push_warning("TapTapPC CloudSaveList error: " + _cstr(r->error->message));
				}
			}
			emit_signal("on_cloud_save_list", JSON::stringify(arr));
			break;
		}
		case TapEventID::CloudSaveCreate: {
			Dictionary d;
			if (auto *r = static_cast<TapCloudSaveCreateResponse *>(data)) {
				if (r->error == nullptr && r->save != nullptr) {
					d = _cloud_info_to_dict(r->save);
				} else if (r->error != nullptr) {
					d["error"] = _cstr(r->error->message);
					UtilityFunctions::push_warning("TapTapPC CloudSaveCreate error: " + _cstr(r->error->message));
				}
			}
			emit_signal("on_cloud_save_created", JSON::stringify(d));
			break;
		}
		case TapEventID::CloudSaveUpdate: {
			Dictionary d;
			if (auto *r = static_cast<TapCloudSaveUpdateResponse *>(data)) {
				if (r->error == nullptr && r->save != nullptr) {
					d = _cloud_info_to_dict(r->save);
				} else if (r->error != nullptr) {
					d["error"] = _cstr(r->error->message);
					UtilityFunctions::push_warning("TapTapPC CloudSaveUpdate error: " + _cstr(r->error->message));
				}
			}
			emit_signal("on_cloud_save_updated", JSON::stringify(d));
			break;
		}
		case TapEventID::CloudSaveDelete: {
			String uuid;
			if (auto *r = static_cast<TapCloudSaveDeleteResponse *>(data)) {
				if (r->error == nullptr) {
					uuid = _cstr(r->uuid);
				} else {
					UtilityFunctions::push_warning("TapTapPC CloudSaveDelete error: " + _cstr(r->error->message));
				}
			}
			emit_signal("on_cloud_save_deleted", uuid);
			break;
		}
		case TapEventID::CloudSaveGetData: {
			String text;
			int size = 0;
			if (auto *r = static_cast<TapCloudSaveGetFileResponse *>(data)) {
				if (r->error == nullptr && r->data != nullptr && r->size > 0) {
					size = (int)r->size;
					std::string buf(static_cast<const char *>(r->data), static_cast<size_t>(r->size));
					text = String::utf8(buf.c_str(), static_cast<int>(buf.size()));
				} else if (r->error != nullptr) {
					UtilityFunctions::push_warning("TapTapPC CloudSaveGetData error: " + _cstr(r->error->message));
				}
			}
			emit_signal("on_cloud_save_data", text, size);
			break;
		}
		case TapEventID::AchievementUnlock: {
			Dictionary d;
			if (auto *r = static_cast<TapAchievementUnlockResponse *>(data)) {
				if (r->error == nullptr && r->achievement != nullptr) {
					d = _ach_info_to_dict(r->achievement);
				}
			}
			emit_signal("on_achievement_unlocked", JSON::stringify(d));
			break;
		}
		case TapEventID::AchievementIncrement: {
			Dictionary d;
			if (auto *r = static_cast<TapAchievementIncrementResponse *>(data)) {
				if (r->error == nullptr && r->achievement != nullptr) {
					d = _ach_info_to_dict(r->achievement);
				}
			}
			emit_signal("on_achievement_incremented", JSON::stringify(d));
			break;
		}
		case TapEventID::ComplianceEnsureRealName: {
			if (auto *r = static_cast<TapComplianceEnsureRealNameResponse *>(data)) {
				String err = (r->error != nullptr) ? _cstr(r->error->message) : String();
				emit_signal("on_real_name_result", (int)r->status, err);
			}
			break;
		}
		case TapEventID::ComplianceActionsEvent: {
			Array arr;
			if (auto *r = static_cast<TapComplianceActionsEvent *>(data)) {
				if (r->actions != nullptr) {
					for (uint32_t i = 0; i < r->count; ++i) {
						Dictionary a;
						a["action_type"] = (int)r->actions[i].action_type;
						a["title"] = _cstr(r->actions[i].title);
						a["description"] = _cstr(r->actions[i].description);
						a["display_duration_seconds"] = (int)r->actions[i].display_duration_seconds;
						arr.append(a);
					}
				}
			}
			emit_signal("on_compliance_actions", JSON::stringify(arr));
			break;
		}
		default:
			break;
	}
}

bool TapTapPC::check_restart(const String &client_id) {
	CharString cid = client_id.utf8();
	return TapSDK_RestartAppIfNecessary(cid.get_data());
}

int TapTapPC::init_sdk(const String &client_id, const String &client_public_key) {
	(void)client_id;
	ErrMsg err = { 0 };
	CharString pk = client_public_key.utf8();
	TapSDK_Init_Result res = TapSDK_Init(&err, pk.get_data());
	int code = static_cast<int>(res);
	if (res == TapSDK_Init_Result::OK) {
		initialized = true;
		_register_all_callbacks();
	} else {
		initialized = false;
		if (err[0] != '\0') {
			UtilityFunctions::push_warning("TapTapPC TapSDK_Init failed: " + _cstr(err));
		}
	}
	emit_signal("on_sdk_initialized", code);
	return code;
}

void TapTapPC::shutdown() {
	if (initialized) {
		_unregister_all_callbacks();
		TapSDK_Shutdown();
		initialized = false;
	}
}

void TapTapPC::run_callbacks() {
	if (initialized) {
		TapSDK_RunCallbacks();
	}
}

int TapTapPC::login(const String &scopes) {
	if (!initialized) {
		return 0;
	}
	CharString sc = scopes.utf8();
	return static_cast<int>(TapUser_AsyncAuthorize(sc.get_data()));
}

String TapTapPC::get_open_id() {
	if (!initialized) {
		return String();
	}
	char buf[256] = { 0 };
	if (TapUser_GetOpenID(buf)) {
		return String::utf8(buf);
	}
	return String();
}

bool TapTapPC::is_game_owned() {
	return initialized ? TapApps_IsOwned() : true;
}

bool TapTapPC::is_dlc_owned(const String &dlc_id) {
	if (!initialized) {
		return false;
	}
	CharString id = dlc_id.utf8();
	return TapDLC_IsOwned(id.get_data());
}

bool TapTapPC::show_dlc_store(const String &dlc_id) {
	if (!initialized) {
		return false;
	}
	CharString id = dlc_id.utf8();
	return TapDLC_ShowStore(id.get_data());
}

int TapTapPC::load_cloud_save_list() {
	if (!initialized) {
		return (int)TapCloudSave_Result_Uninitialized;
	}
	return (int)TapCloudSave_AsyncList(TapCloudSave(), _next_req_id());
}

int TapTapPC::create_cloud_save(const String &name, const String &summary, const String &extra,
		int playtime, const String &data_file_path, const String &cover_file_path) {
	if (!initialized) {
		return (int)TapCloudSave_Result_Uninitialized;
	}
	CharString n = name.utf8();
	CharString s = summary.utf8();
	CharString e = extra.utf8();
	CharString dp = data_file_path.utf8();
	CharString cp = cover_file_path.utf8();
	TapCloudSaveCreateRequest req{};
	req.name = n.get_data();
	req.summary = s.get_data();
	req.extra = extra.is_empty() ? nullptr : e.get_data();
	req.playtime = playtime;
	req.data_file_path = dp.get_data();
	req.cover_file_path = cover_file_path.is_empty() ? nullptr : cp.get_data();
	return (int)TapCloudSave_AsyncCreate(TapCloudSave(), _next_req_id(), &req);
}

int TapTapPC::update_cloud_save(const String &uuid, const String &name, const String &summary,
		const String &extra, int playtime, const String &data_file_path, const String &cover_file_path) {
	if (!initialized) {
		return (int)TapCloudSave_Result_Uninitialized;
	}
	CharString u = uuid.utf8();
	CharString n = name.utf8();
	CharString s = summary.utf8();
	CharString e = extra.utf8();
	CharString dp = data_file_path.utf8();
	CharString cp = cover_file_path.utf8();
	TapCloudSaveUpdateRequest req{};
	req.uuid = u.get_data();
	req.name = n.get_data();
	req.summary = s.get_data();
	req.extra = extra.is_empty() ? nullptr : e.get_data();
	req.playtime = playtime;
	req.data_file_path = dp.get_data();
	req.cover_file_path = cover_file_path.is_empty() ? nullptr : cp.get_data();
	return (int)TapCloudSave_AsyncUpdate(TapCloudSave(), _next_req_id(), &req);
}

int TapTapPC::load_cloud_save_data(const String &uuid, const String &file_id) {
	if (!initialized) {
		return (int)TapCloudSave_Result_Uninitialized;
	}
	CharString u = uuid.utf8();
	CharString f = file_id.utf8();
	TapCloudSaveGetFileRequest req{};
	req.uuid = u.get_data();
	req.file_id = f.get_data();
	return (int)TapCloudSave_AsyncGetData(TapCloudSave(), _next_req_id(), &req);
}

int TapTapPC::delete_cloud_save(const String &uuid) {
	if (!initialized) {
		return (int)TapCloudSave_Result_Uninitialized;
	}
	CharString u = uuid.utf8();
	return (int)TapCloudSave_AsyncDelete(TapCloudSave(), _next_req_id(), u.get_data());
}

int TapTapPC::enable_anti_addiction() {
	if (!initialized) {
		return (int)TapSDK_Result_Uninitialized;
	}
	return (int)TapCompliance_EnableAntiAddiction(TapCompliance());
}

int TapTapPC::ensure_real_name() {
	if (!initialized) {
		return (int)TapSDK_Result_Uninitialized;
	}
	return (int)TapCompliance_AsyncEnsureRealName(TapCompliance(), _next_req_id());
}

int TapTapPC::unlock_achievement(const String &achievement_id) {
	if (!initialized) {
		return (int)TapSDK_Result_Uninitialized;
	}
	CharString id = achievement_id.utf8();
	TapAchievementUnlockRequest req{};
	req.achievement_id = id.get_data();
	return (int)TapAchievement_AsyncUnlock(TapAchievement(), _next_req_id(), &req);
}

int TapTapPC::increment_achievement(const String &achievement_id, int steps) {
	if (!initialized) {
		return (int)TapSDK_Result_Uninitialized;
	}
	CharString id = achievement_id.utf8();
	TapAchievementIncrementRequest req{};
	req.achievement_id = id.get_data();
	req.steps = steps;
	return (int)TapAchievement_AsyncIncrement(TapAchievement(), _next_req_id(), &req);
}

int TapTapPC::show_achievements() {
	if (!initialized) {
		return (int)TapSDK_Result_Uninitialized;
	}
	return (int)TapAchievement_ShowAchievements(TapAchievement());
}
