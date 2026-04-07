#pragma once
#include <vector>
#include <string>
#include <optional>
#include <ctime>
#include <cJSON.h>
#include <mutex>
#include <map>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include "application.h"

enum class AlarmRepeatType {
    Once,
    Everyday,
    Weekly,
    Workday
};

struct Alarm {
    int id;
    int year;   // 年份
    int month;  // 月份 (1-12)
    int day;    // 日期 (1-31)
    int hour;   // 小时 (0-23)
    int minute; // 分钟 (0-59)
    AlarmRepeatType repeat;
    uint8_t week_mask; // bit0=Sunday, bit1=Monday, ... bit6=Saturday
    bool enabled;
    std::string label;
    time_t timestamp; // 仅一次性闹钟用
};

class AlarmManager {
public:
    static AlarmManager& GetInstance();

    bool AddAlarm(const Alarm& alarm, int* out_id = nullptr);
    bool DeleteAlarm(int id);
    bool UpdateAlarm(const Alarm& alarm);
    std::optional<Alarm> GetAlarm(int id) const;
    std::vector<Alarm> ListAlarms() const;
    bool AddAlarmAfter(int after_seconds, AlarmRepeatType repeat, const std::string& label, int* out_id);

    // 检查当前时间是否有闹钟触发，返回所有应触发的闹钟
    std::vector<Alarm> CheckAlarms(time_t now) const;
    bool IsAlarmTriggered(int id) const;
    std::string GetAlarmVoicePrompt(const Alarm& alarm) const;
    bool HandleVoiceCommand(const std::string& command, int alarm_id);
    std::string GetAlarmStatusText(const Alarm& alarm) const;

    void StartReminderTask(const Alarm& alarm);
    void StopReminderTask(int alarm_id);

    bool CancelAlarm(int alarm_id);
    bool PauseAlarm(int alarm_id);
    bool DelayAlarm(int alarm_id, int minutes);
    std::string GetAlarmResponseText(const std::string& command, int alarm_id) const;

    void LoadFromNVS();
    void SaveToNVS();

private:
    AlarmManager();
    ~AlarmManager();
    
    static void ReminderTask(void* arg);
    
    std::vector<Alarm> alarms_;
    int next_id_;
    std::map<int, TaskHandle_t> reminder_tasks_;
    std::mutex reminder_mutex_;
};

void alarm_to_json(const Alarm& a, cJSON* obj);