#include "alarm_manager.h"
#include <nvs.h>
#include <nvs_flash.h>
#include <cJSON.h>
#include <algorithm>
#include <esp_log.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#define NVS_NAMESPACE "alarm"
#define NVS_KEY "alarms"
#define TAG "AlarmManager"
#define REMINDER_TASK_STACK_SIZE 4096
#define MAX_REMINDERS 5

AlarmManager& AlarmManager::GetInstance() {
    static AlarmManager instance;
    return instance;
}

AlarmManager::AlarmManager() : next_id_(1) {
    LoadFromNVS();
    time_t now = time(NULL);
    struct tm tm_now;
    localtime_r(&now, &tm_now);
    int current_year = tm_now.tm_year + 1900;
    int current_month = tm_now.tm_mon + 1;
    int current_day = tm_now.tm_mday;
    int current_hour = tm_now.tm_hour;
    int current_minute = tm_now.tm_min;
    
    auto it = alarms_.begin();
    while (it != alarms_.end()) {
        if (it->repeat == AlarmRepeatType::Once) {
            bool is_expired = false;
            if (it->year < current_year) {
                is_expired = true;
            } else if (it->year == current_year) {
                if (it->month < current_month) {
                    is_expired = true;
                } else if (it->month == current_month) {
                    if (it->day < current_day) {
                        is_expired = true;
                    } else if (it->day == current_day) {
                        if (it->hour < current_hour) {
                            is_expired = true;
                        } else if (it->hour == current_hour) {
                            if (it->minute < current_minute) {
                                is_expired = true;
                            }
                        }
                    }
                }
            }
            
            if (is_expired) {
                it = alarms_.erase(it);
            } else {
                ++it;
            }
        } else {
            ++it;
        }
    }
    if (!alarms_.empty()) {
        SaveToNVS();
    }
}

AlarmManager::~AlarmManager() {
    std::lock_guard<std::mutex> lock(reminder_mutex_);
    for (auto& [id, task] : reminder_tasks_) {
        vTaskDelete(task);
    }
    reminder_tasks_.clear();
}

void AlarmManager::StartReminderTask(const Alarm& alarm) {
    std::lock_guard<std::mutex> lock(reminder_mutex_);
    auto it = reminder_tasks_.find(alarm.id);
    if (it != reminder_tasks_.end()) {
        vTaskDelete(it->second);
        reminder_tasks_.erase(it);
    }
    
    TaskHandle_t task_handle;
    xTaskCreate(ReminderTask, "reminder_task", REMINDER_TASK_STACK_SIZE, 
                new Alarm(alarm), 5, &task_handle);
    reminder_tasks_[alarm.id] = task_handle;
}

void AlarmManager::StopReminderTask(int alarm_id) {
    std::lock_guard<std::mutex> lock(reminder_mutex_);
    auto it = reminder_tasks_.find(alarm_id);
    if (it != reminder_tasks_.end()) {
        vTaskDelete(it->second);
        reminder_tasks_.erase(it);
    }
}

void AlarmManager::ReminderTask(void* arg) {
    Alarm* alarm = static_cast<Alarm*>(arg);
    AlarmManager& manager = AlarmManager::GetInstance();
    Application& app = Application::GetInstance();
    
    int reminder_count = 0;
    
    while (reminder_count < MAX_REMINDERS && manager.IsAlarmTriggered(alarm->id)) {
        char message[256];
        if (reminder_count == 0) {
            snprintf(message, sizeof(message), 
                "（闹钟时间：%02d:%02d 到喽，提醒用户。这是第%d次提醒，请说\"取消闹钟\"来关闭闹钟，或者等待下一分钟再次提醒）", 
                alarm->hour, alarm->minute, reminder_count + 1);
        } else {
            snprintf(message, sizeof(message), 
                "（闹钟时间：%02d:%02d 到喽，这是第%d次提醒，请说\"取消闹钟\"来关闭闹钟，或者等待下一分钟再次提醒）", 
                alarm->hour, alarm->minute, reminder_count + 1);
        }
        app.AbortSpeaking(kAbortReasonNone);
        app.WakeWordInvoke(message);
        ESP_LOGI(TAG, "Reminder %d for alarm %d: %s", reminder_count + 1, alarm->id, message);
        
        reminder_count++;
        if (!manager.IsAlarmTriggered(alarm->id)) {
            ESP_LOGI(TAG, "Alarm %d was cancelled after %d reminders", alarm->id, reminder_count);
            break;
        }
        
        vTaskDelay(pdMS_TO_TICKS(60000));
    }
    
    if (reminder_count >= MAX_REMINDERS) {
        if (alarm->repeat == AlarmRepeatType::Once) {
            manager.DeleteAlarm(alarm->id);
            ESP_LOGI(TAG, "Deleted one-time alarm %d after %d reminders without response", 
                    alarm->id, MAX_REMINDERS);
        } else {
            Alarm updated_alarm = *alarm;
            updated_alarm.enabled = false;
            manager.UpdateAlarm(updated_alarm);
            ESP_LOGI(TAG, "Disabled repeating alarm %d after %d reminders without response", 
                    alarm->id, MAX_REMINDERS);
        }
    }
    delete alarm;
    manager.StopReminderTask(alarm->id);
}

bool AlarmManager::AddAlarm(const Alarm& alarm, int* out_id) {
    Alarm new_alarm = alarm;
    new_alarm.id = next_id_++;
    alarms_.push_back(new_alarm);
    SaveToNVS();
    if (out_id) *out_id = new_alarm.id;
    return true;
}

bool AlarmManager::DeleteAlarm(int id) {
    size_t original_size = alarms_.size();
    auto it = std::remove_if(alarms_.begin(), alarms_.end(), [id](const Alarm& a){ return a.id == id; });
    alarms_.erase(it, alarms_.end());
    
    if (alarms_.size() == original_size) {
        return false;
    }
    
    SaveToNVS();
    if (alarms_.empty()) {
        next_id_ = 1;
    }
    ESP_LOGI(TAG, "Deleted alarm %d, remaining alarms: %zu", id, alarms_.size());
    return true;
}

bool AlarmManager::UpdateAlarm(const Alarm& alarm) {
    for (auto& a : alarms_) {
        if (a.id == alarm.id) {
            a = alarm;
            SaveToNVS();
            return true;
        }
    }
    return false;
}

std::optional<Alarm> AlarmManager::GetAlarm(int id) const {
    for (const auto& a : alarms_) {
        if (a.id == id) return a;
    }
    return std::nullopt;
}

std::vector<Alarm> AlarmManager::ListAlarms() const {
    return alarms_;
}

std::vector<Alarm> AlarmManager::CheckAlarms(time_t now) const {
    std::vector<Alarm> triggered;
    struct tm tm_now;
    localtime_r(&now, &tm_now);
    int wday = tm_now.tm_wday; // 0=Sunday
    int year = tm_now.tm_year + 1900;
    int month = tm_now.tm_mon + 1;
    int day = tm_now.tm_mday;
    int hour = tm_now.tm_hour;
    int minute = tm_now.tm_min;

    //ESP_LOGI(TAG, "Checking alarms at %d-%02d-%02d %02d:%02d:%02d", 
    //    year, month, day, hour, minute, tm_now.tm_sec);
    //ESP_LOGI(TAG, "Current alarms count: %d", (int)alarms_.size());

    for (const auto& a : alarms_) {
        // ESP_LOGI(TAG, "Checking alarm %d: %d-%02d-%02d %02d:%02d, repeat=%d, enabled=%d", 
        //     a.id, a.year, a.month, a.day, a.hour, a.minute, (int)a.repeat, a.enabled);
        if (!a.enabled) {
            ESP_LOGI(TAG, "Alarm %d is disabled, skipping", a.id);
            continue;
        }
        switch (a.repeat) {
            case AlarmRepeatType::Once:
                if (a.year == year && a.month == month && a.day == day &&
                    a.hour == hour && a.minute == minute) {
                    ESP_LOGI(TAG, "One-time alarm %d triggered!", a.id);
                    triggered.push_back(a);
                }
                break;
            case AlarmRepeatType::Everyday:
                if (a.hour == hour && a.minute == minute) {
                    ESP_LOGI(TAG, "Everyday alarm %d triggered!", a.id);
                    triggered.push_back(a);
                }
                break;
            case AlarmRepeatType::Weekly:
                if ((a.week_mask & (1 << wday)) && a.hour == hour && a.minute == minute) {
                    ESP_LOGI(TAG, "Weekly alarm %d triggered!", a.id);
                    triggered.push_back(a);
                }
                break;
            case AlarmRepeatType::Workday:
                if (wday >= 1 && wday <= 5 && a.hour == hour && a.minute == minute) {
                    ESP_LOGI(TAG, "Workday alarm %d triggered!", a.id);
                    triggered.push_back(a);
                }
                break;
        }
    }
    return triggered;
}


void alarm_to_json(const Alarm& a, cJSON* obj) {
    cJSON_AddNumberToObject(obj, "id", a.id);
    cJSON_AddNumberToObject(obj, "year", a.year);
    cJSON_AddNumberToObject(obj, "month", a.month);
    cJSON_AddNumberToObject(obj, "day", a.day);
    cJSON_AddNumberToObject(obj, "hour", a.hour);
    cJSON_AddNumberToObject(obj, "minute", a.minute);
    cJSON_AddNumberToObject(obj, "repeat", (int)a.repeat);
    cJSON_AddNumberToObject(obj, "week_mask", a.week_mask);
    cJSON_AddBoolToObject(obj, "enabled", a.enabled);
    cJSON_AddStringToObject(obj, "label", a.label.c_str());
    cJSON_AddNumberToObject(obj, "timestamp", a.timestamp);
}

static Alarm alarm_from_json(const cJSON* obj) {
    Alarm a;
    a.id = cJSON_GetObjectItem(obj, "id")->valueint;
    cJSON* year_item = cJSON_GetObjectItem(obj, "year");
    cJSON* month_item = cJSON_GetObjectItem(obj, "month");
    cJSON* day_item = cJSON_GetObjectItem(obj, "day");
    
    if (year_item && month_item && day_item) {
        a.year = year_item->valueint;
        a.month = month_item->valueint;
        a.day = day_item->valueint;
    } else {
        cJSON* timestamp_item = cJSON_GetObjectItem(obj, "timestamp");
        if (timestamp_item && timestamp_item->valuedouble > 0) {
            time_t timestamp = (time_t)timestamp_item->valuedouble;
            struct tm tm_alarm;
            localtime_r(&timestamp, &tm_alarm);
            a.year = tm_alarm.tm_year + 1900;
            a.month = tm_alarm.tm_mon + 1;
            a.day = tm_alarm.tm_mday;
        } else {
            time_t now = time(NULL);
            struct tm tm_now;
            localtime_r(&now, &tm_now);
            a.year = tm_now.tm_year + 1900;
            a.month = tm_now.tm_mon + 1;
            a.day = tm_now.tm_mday;
        }
    }
    
    a.hour = cJSON_GetObjectItem(obj, "hour")->valueint;
    a.minute = cJSON_GetObjectItem(obj, "minute")->valueint;
    a.repeat = (AlarmRepeatType)cJSON_GetObjectItem(obj, "repeat")->valueint;
    a.week_mask = cJSON_GetObjectItem(obj, "week_mask")->valueint;
    a.enabled = cJSON_GetObjectItem(obj, "enabled")->valueint;
    a.label = cJSON_GetObjectItem(obj, "label")->valuestring;
    a.timestamp = cJSON_GetObjectItem(obj, "timestamp")->valuedouble;
    return a;
}

void AlarmManager::SaveToNVS() {
    nvs_handle_t handle;
    if (nvs_open(NVS_NAMESPACE, NVS_READWRITE, &handle) != ESP_OK) return;
    cJSON* arr = cJSON_CreateArray();
    for (const auto& a : alarms_) {
        cJSON* obj = cJSON_CreateObject();
        alarm_to_json(a, obj);
        cJSON_AddItemToArray(arr, obj);
    }
    char* json_str = cJSON_PrintUnformatted(arr);
    nvs_set_str(handle, NVS_KEY, json_str);
    nvs_commit(handle);
    nvs_close(handle);
    cJSON_free(json_str);
    cJSON_Delete(arr);
    if (alarms_.empty()) {
        next_id_ = 1;
    }
}

void AlarmManager::LoadFromNVS() {
    nvs_handle_t handle;
    size_t len = 0;
    if (nvs_open(NVS_NAMESPACE, NVS_READONLY, &handle) != ESP_OK) return;
    if (nvs_get_str(handle, NVS_KEY, NULL, &len) != ESP_OK || len == 0) {
        nvs_close(handle);
        return;
    }
    char* json_str = (char*)malloc(len);
    if (nvs_get_str(handle, NVS_KEY, json_str, &len) == ESP_OK) {
        cJSON* arr = cJSON_Parse(json_str);
        if (arr && cJSON_IsArray(arr)) {
            alarms_.clear();
            int max_id = 0;
            cJSON* item = nullptr;
            cJSON_ArrayForEach(item, arr) {
                Alarm a = alarm_from_json(item);
                alarms_.push_back(a);
                if (a.id > max_id) max_id = a.id;
            }
            next_id_ = max_id + 1;
        }
        cJSON_Delete(arr);
    }
    free(json_str);
    nvs_close(handle);
}

bool AlarmManager::AddAlarmAfter(int after_seconds, AlarmRepeatType repeat, const std::string& label, int* out_id) {
    time_t now = time(NULL);
    time_t target = now + after_seconds;
    struct tm tm_alarm;
    localtime_r(&target, &tm_alarm);

    Alarm alarm;
    alarm.label = label;
    alarm.enabled = true;
    alarm.repeat = repeat;
    alarm.year = tm_alarm.tm_year + 1900;
    alarm.month = tm_alarm.tm_mon + 1;
    alarm.day = tm_alarm.tm_mday;
    alarm.hour = tm_alarm.tm_hour;
    alarm.minute = tm_alarm.tm_min;
    
    if (repeat == AlarmRepeatType::Once) {
        alarm.timestamp = target;
        alarm.week_mask = 0;
    } else if (repeat == AlarmRepeatType::Everyday) {
        alarm.timestamp = 0;
        alarm.week_mask = 0;
    } else {
    }
    return AddAlarm(alarm, out_id);
}

bool AlarmManager::IsAlarmTriggered(int id) const {
    for (const auto& alarm : alarms_) {
        if (alarm.id == id && alarm.enabled) {
            time_t now = time(NULL);
            struct tm tm_now;
            localtime_r(&now, &tm_now);
            int year = tm_now.tm_year + 1900;
            int month = tm_now.tm_mon + 1;
            int day = tm_now.tm_mday;
            int hour = tm_now.tm_hour;
            int minute = tm_now.tm_min;
            
            switch (alarm.repeat) {
                case AlarmRepeatType::Once:
                    if (alarm.year == year && alarm.month == month && alarm.day == day &&
                        alarm.hour == hour && alarm.minute == minute) {
                        return true;
                    }
                    break;
                case AlarmRepeatType::Everyday:
                    if (alarm.hour == hour && alarm.minute == minute) {
                        return true;
                    }
                    break;
                case AlarmRepeatType::Weekly:
                    if ((alarm.week_mask & (1 << tm_now.tm_wday)) && 
                        alarm.hour == hour && alarm.minute == minute) {
                        return true;
                    }
                    break;
                case AlarmRepeatType::Workday:
                    if (tm_now.tm_wday >= 1 && tm_now.tm_wday <= 5 && 
                        alarm.hour == hour && alarm.minute == minute) {
                        return true;
                    }
                    break;
            }
        }
    }
    return false;
}

std::string AlarmManager::GetAlarmVoicePrompt(const Alarm& alarm) const {
    char buffer[256];
    const char* repeat_str = "";
    switch (alarm.repeat) {
        case AlarmRepeatType::Once:
            repeat_str = "一次性";
            break;
        case AlarmRepeatType::Everyday:
            repeat_str = "每天";
            break;
        case AlarmRepeatType::Weekly:
            repeat_str = "每周";
            break;
        case AlarmRepeatType::Workday:
            repeat_str = "工作日";
            break;
    }
    
    if (alarm.repeat == AlarmRepeatType::Once) {
        snprintf(buffer, sizeof(buffer), 
            "已设置%s闹钟，时间 %d年%d月%d日 %02d:%02d，标签：%s",
            repeat_str, alarm.year, alarm.month, alarm.day, alarm.hour, alarm.minute, 
            alarm.label.empty() ? "无" : alarm.label.c_str());
    } else {
        snprintf(buffer, sizeof(buffer), 
            "已设置%s闹钟，时间 %02d:%02d，标签：%s",
            repeat_str, alarm.hour, alarm.minute, 
            alarm.label.empty() ? "无" : alarm.label.c_str());
    }
    
    return std::string(buffer);
}

std::string AlarmManager::GetAlarmStatusText(const Alarm& alarm) const {
    char buffer[256];
    const char* repeat_str = "";
    switch (alarm.repeat) {
        case AlarmRepeatType::Once:
            repeat_str = "一次性";
            break;
        case AlarmRepeatType::Everyday:
            repeat_str = "每天";
            break;
        case AlarmRepeatType::Weekly:
            repeat_str = "每周";
            break;
        case AlarmRepeatType::Workday:
            repeat_str = "工作日";
            break;
    }
    
    if (alarm.repeat == AlarmRepeatType::Once) {
        snprintf(buffer, sizeof(buffer), 
            "%s闹钟 %d年%d月%d日 %02d:%02d %s",
            repeat_str, alarm.year, alarm.month, alarm.day, alarm.hour, alarm.minute, 
            alarm.label.empty() ? "" : alarm.label.c_str());
    } else {
        snprintf(buffer, sizeof(buffer), 
            "%s闹钟 %02d:%02d %s",
            repeat_str, alarm.hour, alarm.minute, 
            alarm.label.empty() ? "" : alarm.label.c_str());
    }
    
    return std::string(buffer);
}

bool AlarmManager::CancelAlarm(int alarm_id) {
    auto alarm = GetAlarm(alarm_id);
    if (!alarm) {
        return false;
    }
    
    if (DeleteAlarm(alarm_id)) {
        return true;
    }
    return false;
}

bool AlarmManager::PauseAlarm(int alarm_id) {
    auto alarm = GetAlarm(alarm_id);
    if (!alarm) {
        return false;
    }
    
    if (alarm->repeat == AlarmRepeatType::Once) {
        return false;
    }
    
    Alarm updated = *alarm;
    updated.enabled = false;
    if (UpdateAlarm(updated)) {
        return true;
    }
    return false;
}

bool AlarmManager::DelayAlarm(int alarm_id, int minutes) {
    auto alarm = GetAlarm(alarm_id);
    if (!alarm) {
        return false;
    }
    
    time_t now = time(NULL);
    time_t new_time = now + minutes * 60;
    struct tm tm_new;
    localtime_r(&new_time, &tm_new);
    
    Alarm updated = *alarm;
    updated.year = tm_new.tm_year + 1900;
    updated.month = tm_new.tm_mon + 1;
    updated.day = tm_new.tm_mday;
    updated.hour = tm_new.tm_hour;
    updated.minute = tm_new.tm_min;
    if (alarm->repeat == AlarmRepeatType::Once) {
        updated.timestamp = new_time;
    }
    
    if (UpdateAlarm(updated)) {
        ESP_LOGI(TAG, "Alarm %d delayed by %d minutes successfully", alarm_id, minutes);
        return true;
    }
    return false;
}

std::string AlarmManager::GetAlarmResponseText(const std::string& command, int alarm_id) const {
    auto alarm = GetAlarm(alarm_id);
    if (!alarm) {
        return "闹钟不存在";
    }
    
    if (command == "取消闹钟" || command == "关闭闹钟") {
        return "已取消闹钟";
    }
    
    if (command == "暂停闹钟" || command == "稍后提醒") {
        if (alarm->repeat == AlarmRepeatType::Once) {
            return "一次性闹钟不能暂停，请使用取消或延迟";
        }
        return "已暂停闹钟";
    }
    
    if (command == "延迟5分钟" || command == "5分钟后提醒") {
        return "已将闹钟延迟5分钟";
    }
    
    if (command == "延迟10分钟" || command == "10分钟后提醒") {
        return "已将闹钟延迟10分钟";
    }
    
    return "未知的闹钟命令";
}

bool AlarmManager::HandleVoiceCommand(const std::string& command, int alarm_id) {
    if (command == "取消闹钟" || command == "关闭闹钟") {
        return CancelAlarm(alarm_id);
    }
    
    if (command == "暂停闹钟" || command == "稍后提醒") {
        return PauseAlarm(alarm_id);
    }
    
    if (command == "延迟5分钟" || command == "5分钟后提醒") {
        return DelayAlarm(alarm_id, 5);
    }
    
    if (command == "延迟10分钟" || command == "10分钟后提醒") {
        return DelayAlarm(alarm_id, 10);
    }
    
    ESP_LOGW(TAG, "Unknown voice command for alarm %d: %s", alarm_id, command.c_str());
    return false;
}