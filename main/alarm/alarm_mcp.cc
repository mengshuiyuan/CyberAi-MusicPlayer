#include "alarm_manager.h"
#include "mcp_server.h"
#include <esp_log.h>
#include <ctime>

#define TAG "AlarmMcp"

void RegisterAlarmMcpTools() {
    auto& mcp = McpServer::GetInstance();

    mcp.AddTool("self.alarm.add",
        "添加一个闹钟（最多10个）。\n参数: year(年份, 可选，默认为当前年份), month(月份, 1, 可选，默认为当前月份), day(日期, 1 可选，默认为当前日期), hour(小时, 0-23), minute(分钟, 0-59), repeat(重复类型, 可选: once=一次性, everyday=每天, weekly=每周, workday=工作日), week_mask(周掩码, 仅weekly用, bit0=周日, bit1周一...bit6=周六, 可选), label(闹钟标签), timestamp(仅once用, UNIX时间戳, 可选)。\n返回: 新闹钟ID(字符串)。\n注意: repeat 必须为指定值，闹钟总数上限为10个，超出将无法添加。",
        PropertyList({
            Property("hour", kPropertyTypeInteger, 0, 23),
            Property("minute", kPropertyTypeInteger, 0, 59),
            Property("repeat", kPropertyTypeString),
            Property("label", kPropertyTypeString)
        }), [](const PropertyList& props) -> ReturnValue {
            auto alarms = AlarmManager::GetInstance().ListAlarms();
            if (alarms.size() >= 10) {
                ESP_LOGW(TAG, "Cannot add alarm: maximum limit (10) reached");
                return "闹钟数量已达上限（10个），请先删除部分闹钟后再添加。";
            }
            
            // 获取当前时间作为默认值
            time_t now = time(NULL);
            struct tm tm_now;
            localtime_r(&now, &tm_now);
            
            Alarm alarm;
            alarm.year = tm_now.tm_year + 1900; // 默认当前年份
            alarm.month = tm_now.tm_mon + 1; // 默认当前月份
            alarm.day = tm_now.tm_mday;          // 默认当前日期
            alarm.hour = props["hour"].value<int>();
            alarm.minute = props["minute"].value<int>();
            std::string repeat = props["repeat"].value<std::string>();
            if (repeat == "once") alarm.repeat = AlarmRepeatType::Once;
            else if (repeat == "everyday") alarm.repeat = AlarmRepeatType::Everyday;
            else if (repeat == "weekly") alarm.repeat = AlarmRepeatType::Weekly;
            else if (repeat == "workday") alarm.repeat = AlarmRepeatType::Workday;
            else {
                ESP_LOGW(TAG, "Invalid repeat type: %s", repeat.c_str());
                return "Invalid repeat type, 可选值: once, everyday, weekly, workday";
            }
            alarm.week_mask = 0;  // 默认值
            alarm.label = props["label"].value<std::string>();
            alarm.enabled = true;
            alarm.timestamp = 0;  // 默认值
            
            ESP_LOGI(TAG, "Adding alarm: %d-%02d-%02d %02d:%02d, repeat=%s, label=%s, timestamp=%lld", 
                alarm.year, alarm.month, alarm.day, alarm.hour, alarm.minute, repeat.c_str(), alarm.label.c_str(), alarm.timestamp);
            
            int id;
            if (AlarmManager::GetInstance().AddAlarm(alarm, &id)) {
                ESP_LOGI(TAG, "Alarm added successfully with id=%d", id);
                return std::to_string(id);
            }
            ESP_LOGE(TAG, "Failed to add alarm");
            return "Failed to add alarm";
        });

    mcp.AddTool("self.alarm.delete",
        "根据id删除一个闹钟。\n参数: id(闹钟ID, 整数)。\n返回: true(成功) 或 'Alarm not found'(未找到)。",
        PropertyList({
            Property("id", kPropertyTypeInteger)
        }), [](const PropertyList& props) -> ReturnValue {
            int id = props["id"].value<int>();
            if (AlarmManager::GetInstance().DeleteAlarm(id)) return true;
            return "Alarm not found";
        });

    mcp.AddTool("self.alarm.update",
        "修改一个闹钟。\n参数: id(闹钟ID), year(年份), month(月份, 1-12), day(日期, 1-31), hour(小时, 0-23), minute(分钟, 0-59), repeat(重复类型, 可选: once, everyday, weekly, workday), week_mask(周掩码, 仅weekly用), label(标签), enabled(是否启用), timestamp(仅once用, UNIX时间戳)。\n返回: true(成功) 或 'Alarm not found'(未找到)。",
        PropertyList({
            Property("id", kPropertyTypeInteger),
            Property("year", kPropertyTypeInteger, 2024, 2100),
            Property("month", kPropertyTypeInteger, 1, 12),
            Property("day", kPropertyTypeInteger, 1, 31),
            Property("hour", kPropertyTypeInteger, 0, 23),
            Property("minute", kPropertyTypeInteger, 0, 59),
            Property("repeat", kPropertyTypeString),
            Property("week_mask", kPropertyTypeInteger, 0, 0x7F),
            Property("label", kPropertyTypeString),
            Property("enabled", kPropertyTypeBoolean),
            Property("timestamp", kPropertyTypeInteger, 0, 2147483647)
        }), [](const PropertyList& props) -> ReturnValue {
            Alarm alarm;
            alarm.id = props["id"].value<int>();
            alarm.year = props["year"].value<int>();
            alarm.month = props["month"].value<int>();
            alarm.day = props["day"].value<int>();
            alarm.hour = props["hour"].value<int>();
            alarm.minute = props["minute"].value<int>();
            std::string repeat = props["repeat"].value<std::string>();
            if (repeat == "once") alarm.repeat = AlarmRepeatType::Once;
            else if (repeat == "everyday") alarm.repeat = AlarmRepeatType::Everyday;
            else if (repeat == "weekly") alarm.repeat = AlarmRepeatType::Weekly;
            else if (repeat == "workday") alarm.repeat = AlarmRepeatType::Workday;
            else return "Invalid repeat type, 可选值: once, everyday, weekly, workday";
            alarm.week_mask = props["week_mask"].has_default_value() ? props["week_mask"].value<int>() : 0;
            alarm.label = props["label"].value<std::string>();
            alarm.enabled = props["enabled"].value<bool>();
            alarm.timestamp = props["timestamp"].has_default_value() ? props["timestamp"].value<int>() : 0;
            if (AlarmManager::GetInstance().UpdateAlarm(alarm)) return true;
            return "Alarm not found";
        });

    mcp.AddTool("self.alarm.get",
        "根据id查询一个闹钟。\n参数: id(闹钟ID, 整数)。\n返回: 闹钟json对象，未找到返回 'Alarm not found'。",
        PropertyList({
            Property("id", kPropertyTypeInteger)
        }), [](const PropertyList& props) -> ReturnValue {
            int id = props["id"].value<int>();
            auto alarm = AlarmManager::GetInstance().GetAlarm(id);
            if (!alarm) return "Alarm not found";
            cJSON* obj = cJSON_CreateObject();
            alarm_to_json(*alarm, obj);
            char* str = cJSON_PrintUnformatted(obj);
            std::string result(str);
            cJSON_free(str);
            cJSON_Delete(obj);
            return result;
        });

    mcp.AddTool("self.alarm.list",
        "查询所有闹钟。\n参数: 无。\n返回: 闹钟json数组。\n注意: 闹钟总数上限为10个。",
        PropertyList(), [](const PropertyList&) -> ReturnValue {
            auto alarms = AlarmManager::GetInstance().ListAlarms();
            cJSON* arr = cJSON_CreateArray();
            for (const auto& a : alarms) {
                cJSON* obj = cJSON_CreateObject();
                alarm_to_json(a, obj);
                cJSON_AddItemToArray(arr, obj);
            }
            char* str = cJSON_PrintUnformatted(arr);
            std::string result(str);
            cJSON_free(str);
            cJSON_Delete(arr);
            return result;
        });
    mcp.AddTool("self.alarm.add_relative",
        "添加一个相对当前时间的闹钟。\n参数: after_seconds(多少秒后), repeat(重复类型, 可选: once, everyday), label(标签)。\n返回: 新闹钟ID(字符串)。",
        PropertyList({
            Property("after_seconds", kPropertyTypeInteger, 1, 86400*365),
            Property("repeat", kPropertyTypeString),
            Property("label", kPropertyTypeString)
        }), [](const PropertyList& props) -> ReturnValue {
            int after_seconds = props["after_seconds"].value<int>();
            std::string repeat = props["repeat"].value<std::string>();
            AlarmRepeatType repeat_type;
            if (repeat == "once") repeat_type = AlarmRepeatType::Once;
            else if (repeat == "everyday") repeat_type = AlarmRepeatType::Everyday;
            else return "Invalid repeat type, 可选值: once, everyday";
            std::string label = props["label"].value<std::string>();
            int id;
            if (AlarmManager::GetInstance().AddAlarmAfter(after_seconds, repeat_type, label, &id)) return std::to_string(id);
            return "Failed to add alarm";
        });

    mcp.AddTool("self.alarm.add_at_time",
        "添加一个指定具体时间的闹钟。\n参数: hour(小时, 0-23), minute(分钟, 0-59), repeat(重复类型, 可选: once=一次性, everyday=每天, weekly=每周, workday=工作日), label(闹钟标签)。\n返回: 新闹钟ID(字符串)。\n注意: 如果是一次性闹钟，将设置为今天的指定时间；如果是重复闹钟，将按指定规则重复。",
        PropertyList({
            Property("hour", kPropertyTypeInteger, 0, 23),
            Property("minute", kPropertyTypeInteger, 0, 59),
            Property("repeat", kPropertyTypeString),
            Property("label", kPropertyTypeString)
        }), [](const PropertyList& props) -> ReturnValue {
            auto alarms = AlarmManager::GetInstance().ListAlarms();
            if (alarms.size() >= 10) {
                ESP_LOGW(TAG, "Cannot add alarm: maximum limit (10) reached");
                return "闹钟数量已达上限（10个），请先删除部分闹钟后再添加。";
            }
            
            // 获取当前时间
            time_t now = time(NULL);
            struct tm tm_now;
            localtime_r(&now, &tm_now);
            
            Alarm alarm;
            alarm.hour = props["hour"].value<int>();
            alarm.minute = props["minute"].value<int>();
            std::string repeat = props["repeat"].value<std::string>();
            if (repeat == "once") {
                alarm.repeat = AlarmRepeatType::Once;
                alarm.year = tm_now.tm_year + 1900;
                alarm.month = tm_now.tm_mon + 1;
                alarm.day = tm_now.tm_mday;
                // 如果设置的时间已经过了，设置为明天
                if (alarm.hour < tm_now.tm_hour || (alarm.hour == tm_now.tm_hour && alarm.minute <= tm_now.tm_min)) {
                    time_t tomorrow = now + 86400; // 加一天
                    struct tm tm_tomorrow;
                    localtime_r(&tomorrow, &tm_tomorrow);
                    alarm.year = tm_tomorrow.tm_year + 1900;
                    alarm.month = tm_tomorrow.tm_mon + 1;
                    alarm.day = tm_tomorrow.tm_mday;
                }
                alarm.timestamp = 0;
            } else if (repeat == "everyday") {
                alarm.repeat = AlarmRepeatType::Everyday;
                alarm.year = tm_now.tm_year + 1900;
                alarm.month = tm_now.tm_mon + 1;
                alarm.day = tm_now.tm_mday;
                alarm.timestamp = 0;
            } else if (repeat == "weekly") {
                alarm.repeat = AlarmRepeatType::Weekly;
                alarm.year = tm_now.tm_year + 1900;
                alarm.month = tm_now.tm_mon + 1;
                alarm.day = tm_now.tm_mday;
                alarm.week_mask = 0x7F; // 默认每天
                alarm.timestamp = 0;
            } else if (repeat == "workday") {
                alarm.repeat = AlarmRepeatType::Workday;
                alarm.year = tm_now.tm_year + 1900;
                alarm.month = tm_now.tm_mon + 1;
                alarm.day = tm_now.tm_mday;
                alarm.timestamp = 0;
            } else {
                ESP_LOGW(TAG, "Invalid repeat type: %s", repeat.c_str());
                return "Invalid repeat type, 可选值: once, everyday, weekly, workday";
            }
            
            alarm.week_mask = 0;  // 默认值
            alarm.label = props["label"].value<std::string>();
            alarm.enabled = true;
            
            ESP_LOGI(TAG, "Adding alarm at time: %d-%02d-%02d %02d:%02d, repeat=%s, label=%s", 
                alarm.year, alarm.month, alarm.day, alarm.hour, alarm.minute, repeat.c_str(), alarm.label.c_str());
            
            int id;
            if (AlarmManager::GetInstance().AddAlarm(alarm, &id)) {
                ESP_LOGI(TAG, "Alarm added successfully with id=%d", id);
                return std::to_string(id);
            }
            ESP_LOGE(TAG, "Failed to add alarm");
            return "Failed to add alarm";
        });

    mcp.AddTool("self.alarm.get_status",
        "获取闹钟的状态文本。\n参数: alarm_id(闹钟ID)。\n返回: 闹钟状态文本。",
        PropertyList({
            Property("alarm_id", kPropertyTypeInteger)
        }), [](const PropertyList& props) -> ReturnValue {
            int alarm_id = props["alarm_id"].value<int>();
            auto alarm = AlarmManager::GetInstance().GetAlarm(alarm_id);
            if (!alarm) return "Alarm not found";
            return AlarmManager::GetInstance().GetAlarmStatusText(*alarm);
        });

    mcp.AddTool("self.alarm.get_voice_prompt",
        "获取闹钟的语音提示文本。\n参数: alarm_id(闹钟ID)。\n返回: 闹钟语音提示文本。",
        PropertyList({
            Property("alarm_id", kPropertyTypeInteger)
        }), [](const PropertyList& props) -> ReturnValue {
            int alarm_id = props["alarm_id"].value<int>();
            auto alarm = AlarmManager::GetInstance().GetAlarm(alarm_id);
            if (!alarm) return "Alarm not found";
            return AlarmManager::GetInstance().GetAlarmVoicePrompt(*alarm);
        });
}