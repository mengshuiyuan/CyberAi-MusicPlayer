#include <esp_log.h>
#include <esp_err.h>
#include <string>
#include <cstdlib>
#include <cstring>

#include "display.h"
#include "board.h"
#include "application.h"
#include "esp32_music.h"
#include "font_awesome_symbols.h"
#include "audio_codec.h"
#include "settings.h"
#include "assets/lang_config.h"
#include <driver/gpio.h>

#include "esp32_music.h"

#define TAG "Display"

Display::Display() {
    // Notification timer
    esp_timer_create_args_t notification_timer_args = {
        .callback = [](void *arg) {
            Display *display = static_cast<Display*>(arg);
            DisplayLockGuard lock(display);
            lv_obj_add_flag(display->notification_label_, LV_OBJ_FLAG_HIDDEN);
            lv_obj_clear_flag(display->status_label_, LV_OBJ_FLAG_HIDDEN);
        },
        .arg = this,
        .dispatch_method = ESP_TIMER_TASK,
        .name = "notification_timer",
        .skip_unhandled_events = false,
    };
    ESP_ERROR_CHECK(esp_timer_create(&notification_timer_args, &notification_timer_));

    // Create a power management lock
    auto ret = esp_pm_lock_create(ESP_PM_APB_FREQ_MAX, 0, "display_update", &pm_lock_);
    if (ret == ESP_ERR_NOT_SUPPORTED) {
        ESP_LOGI(TAG, "Power management not supported");
    } else {
        ESP_ERROR_CHECK(ret);
    }
}

Display::~Display() {
    if (notification_timer_ != nullptr) {
        esp_timer_stop(notification_timer_);
        esp_timer_delete(notification_timer_);
    }

    if (network_label_ != nullptr) {
        lv_obj_del(network_label_);
        lv_obj_del(notification_label_);
        lv_obj_del(status_label_);
        lv_obj_del(mute_label_);
        lv_obj_del(battery_label_);
        lv_obj_del(battery_charging_);
        lv_obj_del(battery_number_label_);
        lv_obj_del(emotion_label_);
    }
    if( low_battery_popup_ != nullptr ) {
        lv_obj_del(low_battery_popup_);
    }
    if( screensaver != nullptr ) {
        lv_obj_del(screensaver);
        lv_obj_del(data_time);
        lv_obj_del(long_time);
        lv_obj_del(mute_label_2);
        lv_obj_del(battery_label_2);
        lv_obj_del(network_label_2);
        lv_obj_del(adress_label);
        lv_obj_del(weather_label_);
    }
    if (pm_lock_ != nullptr) {
        esp_pm_lock_delete(pm_lock_);
    }
}

void Display::SetStatus(const char* status) {
    DisplayLockGuard lock(this);
    auto& board = Board::GetInstance();
    auto* music = board.GetMusic();
    bool music_playing = music->MusicPlaying();
    if(music_playing)
    {
        lv_label_set_text(status_label_, "");
        return;
    };
    if (status_label_ == nullptr) {
        return;
    }
    lv_label_set_text(status_label_, status);
    lv_obj_clear_flag(status_label_, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(notification_label_, LV_OBJ_FLAG_HIDDEN);

    last_status_update_time_ = std::chrono::system_clock::now();
}

void Display::ShowNotification(const std::string &notification, int duration_ms) {
    ShowNotification(notification.c_str(), duration_ms);
}

void Display::ShowNotification(const char* notification, int duration_ms) {
    DisplayLockGuard lock(this);
    if (notification_label_ == nullptr) {
        return;
    }
    lv_label_set_text(notification_label_, notification);
    //lv_obj_clear_flag(notification_label_, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(status_label_, LV_OBJ_FLAG_HIDDEN);
    auto& board = Board::GetInstance();
    auto* music = board.GetMusic();
    bool music_playing = music->MusicPlaying();
    if(music_playing)
    {
        lv_obj_clear_flag(notification_label_, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(music_time_,LV_OBJ_FLAG_HIDDEN);
        
        //vTaskDelay(pdMS_TO_TICKS(1000));
        //lv_obj_clear_flag(music_time_,LV_OBJ_FLAG_HIDDEN);
    }
    else{
        lv_obj_clear_flag(notification_label_, LV_OBJ_FLAG_HIDDEN);
    }

    esp_timer_stop(notification_timer_);
    ESP_ERROR_CHECK(esp_timer_start_once(notification_timer_, duration_ms * 1000));

}
void Display::UpdataDisChange()
{
    auto& app = Application::GetInstance();
    auto& board = Board::GetInstance();
    auto* music = board.GetMusic();
    bool music_playing = music->MusicPlaying();
    Esp32Music::DisplayMode music_dis_mode = music->GetDisplayMode();
    
    auto device_state = app.GetDeviceState();
    // if(update_time==0)
    // {
    //     //app.TriggerWakeWord("请获取当前的地址");
    //     if(!address_.empty())
    //     {
    //         update_time++;
    //         lv_label_set_text(adress_label, address_.c_str());
    //         ESP_LOGI(TAG,"已获取到地址：%s",address_.c_str());
    //     }else {
    //         //ESP_LOGI(TAG,"地址为空：%s",address_.c_str());
    //     }
        
    // }

    DisplayLockGuard lock(this);
    if(device_state == kDeviceStateListening||device_state == kDeviceStateSpeaking)
    {
        if(!lv_obj_has_flag(screensaver, LV_OBJ_FLAG_HIDDEN))
        {
            lv_obj_add_flag(screensaver,LV_OBJ_FLAG_HIDDEN);
        }
        if(!lv_obj_has_flag(sd_music_image_, LV_OBJ_FLAG_HIDDEN))
        {
            lv_obj_add_flag(sd_music_image_,LV_OBJ_FLAG_HIDDEN);
        }
        if(lv_obj_has_flag(chat_message_label_, LV_OBJ_FLAG_HIDDEN))
        {
            lv_obj_clear_flag(chat_message_label_,LV_OBJ_FLAG_HIDDEN);
        }
        if(!lv_obj_has_flag(lyrics_box, LV_OBJ_FLAG_HIDDEN))
        {
            lv_obj_add_flag(lyrics_box,LV_OBJ_FLAG_HIDDEN);
            
        }
        if(!lv_obj_has_flag(music_name_, LV_OBJ_FLAG_HIDDEN))
        {
            vTaskDelay(pdMS_TO_TICKS(300));
            lv_obj_add_flag(music_name_,LV_OBJ_FLAG_HIDDEN);
            
        }
        if(!lv_obj_has_flag(artist_name_, LV_OBJ_FLAG_HIDDEN))
        {
            vTaskDelay(pdMS_TO_TICKS(300));
            lv_obj_add_flag(artist_name_,LV_OBJ_FLAG_HIDDEN);
            
        }
        if(!lv_obj_has_flag(music_time_, LV_OBJ_FLAG_HIDDEN))
        {
            //lv_obj_clear_flag(status_label_, LV_OBJ_FLAG_HIDDEN);
            lv_obj_add_flag(music_time_,LV_OBJ_FLAG_HIDDEN);
            //lv_obj_set_style_bg_opa(status_label_, LV_OPA_COVER, 0);  // 背景透明度为0
            //lv_obj_set_style_border_opa(status_label_, LV_OPA_TRANSP, 0);  // 边框透明度为0
            //lv_obj_set_style_outline_opa(status_label_, LV_OPA_TRANSP, 0);  // 轮廓透明度为0LV_OPA_COVER
            music_time = 0;

        }
        // if(lv_obj_has_flag(emotion_label_, LV_OBJ_FLAG_HIDDEN))
        // {
        //     lv_obj_clear_flag(emotion_label_,LV_OBJ_FLAG_HIDDEN);
        // }
    }
    else if(device_state == kDeviceStateIdle)
    {
        if(lv_obj_has_flag(screensaver, LV_OBJ_FLAG_HIDDEN)&&!music_playing)
        {
            lv_obj_clear_flag(screensaver,LV_OBJ_FLAG_HIDDEN);
        }
    
        if(play_sd_music)
        {
            vTaskDelay(pdMS_TO_TICKS(300));
            lv_obj_clear_flag(sd_music_image_,LV_OBJ_FLAG_HIDDEN);
        }
        if(music_playing&&!play_sd_music)
        {
            if(music_dis_mode == Esp32Music::DISPLAY_MODE_LYRICS)
            {
                if(lv_obj_has_flag(music_image_, LV_OBJ_FLAG_HIDDEN))
                    lv_obj_clear_flag(music_image_,LV_OBJ_FLAG_HIDDEN);

                if(lv_obj_has_flag(lyrics_box, LV_OBJ_FLAG_HIDDEN))
                {
                    lv_obj_clear_flag(lyrics_box,LV_OBJ_FLAG_HIDDEN);
                    
                }
            }
            else
            {
                if(lv_obj_has_flag(music_name_, LV_OBJ_FLAG_HIDDEN))
                {
                    vTaskDelay(pdMS_TO_TICKS(300));
                    lv_obj_clear_flag(music_name_,LV_OBJ_FLAG_HIDDEN);
                    
                }
                if(lv_obj_has_flag(artist_name_, LV_OBJ_FLAG_HIDDEN))
                {
                    vTaskDelay(pdMS_TO_TICKS(300));
                    lv_obj_clear_flag(artist_name_,LV_OBJ_FLAG_HIDDEN);
                    
                }
            }
            
            music_time++;
            int total_seconds = music->GetTotalDuration();
            //ESP_LOGI(TAG, "音乐总时长:%d",total_seconds);
            int minutes = total_seconds / 60;
            int seconds = total_seconds % 60;
            music_time = music_time >= total_seconds ? total_seconds : music_time;
            //ESP_LOGI(TAG, "音乐进度秒:%d",music_time);
            int current_minutes = music_time / 60;
            int current_seconds = music_time % 60;
            char time_str[32];
            snprintf(time_str, sizeof(time_str), "%d:%02d/%d:%02d",current_minutes,current_seconds, minutes, seconds);
            //ESP_LOGI(TAG, "音乐进度:%s",time_str);
            // 结果: "00:00/3:43"
                DisplayLockGuard lock(this);
            lv_label_set_text(music_time_, time_str);
            if(lv_obj_has_flag(music_time_, LV_OBJ_FLAG_HIDDEN))
            {
                if(lv_obj_has_flag(notification_label_, LV_OBJ_FLAG_HIDDEN))
                {
                    lv_obj_clear_flag(music_time_, LV_OBJ_FLAG_HIDDEN);
                }
                    
                // 设置背景完全透明
            }
            
            
        }
            
            lv_obj_add_flag(emotion_label_,LV_OBJ_FLAG_HIDDEN);
            lv_obj_add_flag(chat_message_label_, LV_OBJ_FLAG_HIDDEN);

    }
        
        //if(lv_obj_has_flag(preview_image_, LV_OBJ_FLAG_HIDDEN)&&music_playing)
        //{
            //lv_obj_clear_flag(preview_image_,LV_OBJ_FLAG_HIDDEN);
            //lv_obj_add_flag(emotion_label_,LV_OBJ_FLAG_HIDDEN);
        //}
        

    
}
void Display::UpdateStatusBar(bool update_all) {
    //esp_task_wdt_reset(); // 喂狗
    auto& app = Application::GetInstance();
    auto& board = Board::GetInstance();
    auto codec = board.GetAudioCodec();
    // Update mute icon
    {
        DisplayLockGuard lock(this);
        if (mute_label_ == nullptr) {
            return;
        }

        // 如果静音状态改变，则更新图标
        if (codec->output_volume() == 0 && !muted_) {
            muted_ = true;
            lv_label_set_text(mute_label_, FONT_AWESOME_VOLUME_MUTE);
            lv_label_set_text(mute_label_2, FONT_AWESOME_VOLUME_MUTE);
        } else if (codec->output_volume() > 0 && muted_) {
            muted_ = false;
            lv_label_set_text(mute_label_, "");
            lv_label_set_text(mute_label_2, "");
        }
    }
    if (app.GetDeviceState() == kDeviceStateIdle) {
        if (last_status_update_time_ + std::chrono::seconds(5) < std::chrono::system_clock::now()) {
            // 更新时间显示
            time_t now = time(NULL);
            struct tm* tm = localtime(&now);
            //ESP_LOGI(TAG, "---时间更新---");
            // 检查系统时间是否已设置（年份大于等于2025）
            if (tm->tm_year >= 2025 - 1900) {
                // 中文星期数组
                const char* weekdays[] = {"日", "一", "二", "三", "四", "五", "六"};
                
                // 格式化不同的时间字符串
                char date_str[32];      // 年月日星期
                char time_str[16];      // 时分
                char full_time_str[48]; // 完整时间显示
                
                // 格式化年月日星期：2025年09月26日 星期五
                strftime(date_str, sizeof(date_str), "%Y年%m月%d日", tm);
                snprintf(full_time_str, sizeof(full_time_str), "%s 星期%s", date_str, weekdays[tm->tm_wday]);
                
                // 格式化时分：HH:MM
                strftime(time_str, sizeof(time_str), "%H:%M", tm);
                
                // 设置状态栏显示（可根据需要选择显示格式）
                // 选项1：只显示时间 "HH:MM"
                SetStatus(time_str);
                
                // 选项2：显示完整时间 "HH:MM 09月26日 周五"
                char compact_date[16];
                strftime(compact_date, sizeof(compact_date), "%m月%d日", tm);
                snprintf(full_time_str, sizeof(full_time_str), "%s 周%s", compact_date, weekdays[tm->tm_wday]);
                // SetStatus(full_time_str);
                
                // 更新界面上的时间显示
                // 可以根据需要选择显示不同的时间格式
                DisplayLockGuard lock(this);
                lv_label_set_text(data_time, time_str); // 只显示时分
                lv_label_set_text(long_time, full_time_str); 
                // 如果需要显示完整日期，可以创建额外的标签控件
                // lv_label_set_text(date_label, full_time_str);
                
                //ESP_LOGI(TAG, "时间更新: %s %s 星期%s", date_str, time_str, weekdays[tm->tm_wday]);
            } else {
                ESP_LOGW(TAG, "系统时间未设置, 当前年份: %d", tm->tm_year + 1900);
                // 可以设置默认显示
                SetStatus("--:--");
                DisplayLockGuard lock(this);
                lv_label_set_text(data_time, "--:--");
            }
            
            last_status_update_time_ = std::chrono::system_clock::now();
        }
    }
    //esp_task_wdt_reset(); // 喂狗
    esp_pm_lock_acquire(pm_lock_);
    // 更新电池图标
    int battery_level;
    bool charging, discharging;
    const char* icon = nullptr;
    if (board.GetBatteryLevel(battery_level, charging, discharging)) {
        if (charging) {
            icon = FONT_AWESOME_BATTERY_CHARGING;
        } else {
            const char* levels[] = {
                FONT_AWESOME_BATTERY_EMPTY, // 0-19%
                FONT_AWESOME_BATTERY_1,    // 20-39%
                FONT_AWESOME_BATTERY_2,    // 40-59%
                FONT_AWESOME_BATTERY_3,    // 60-79%
                FONT_AWESOME_BATTERY_FULL, // 80-99%
                FONT_AWESOME_BATTERY_FULL, // 100%
            };
            icon = levels[battery_level / 20];
        }
        DisplayLockGuard lock(this);
        if (battery_label_ != nullptr && battery_icon_ != icon) {
            battery_icon_ = icon;
            // char buffer[16];  // 足够大的缓冲区
            // snprintf(buffer, sizeof(buffer), "%d%%", battery_level);

            // lv_label_set_text(battery_number_label_, buffer);
            lv_label_set_text(battery_label_, battery_icon_);
            //lv_label_set_text(battery_charging_, charging?"1":"0");
            lv_label_set_text(battery_label_2, battery_icon_);
        }

        if (low_battery_popup_ != nullptr) {
            if (strcmp(icon, FONT_AWESOME_BATTERY_EMPTY) == 0 && discharging) {
                if (lv_obj_has_flag(low_battery_popup_, LV_OBJ_FLAG_HIDDEN)) { // 如果低电量提示框隐藏，则显示
                    lv_obj_clear_flag(low_battery_popup_, LV_OBJ_FLAG_HIDDEN);
                    app.PlaySound(Lang::Sounds::P3_LOW_BATTERY);
                }
            } else {
                // Hide the low battery popup when the battery is not empty
                if (!lv_obj_has_flag(low_battery_popup_, LV_OBJ_FLAG_HIDDEN)) { // 如果低电量提示框显示，则隐藏
                    lv_obj_add_flag(low_battery_popup_, LV_OBJ_FLAG_HIDDEN);
                }
            }
        }
    }

    // 每 10 秒更新一次网络图标
    static int seconds_counter = 0;
    if (update_all || seconds_counter++ % 10 == 0) {
        // 升级固件时，不读取 4G 网络状态，避免占用 UART 资源
        auto device_state = Application::GetInstance().GetDeviceState();
        static const std::vector<DeviceState> allowed_states = {
            kDeviceStateIdle,
            kDeviceStateStarting,
            kDeviceStateWifiConfiguring,
            kDeviceStateListening,
            kDeviceStateActivating,
        };
        if (std::find(allowed_states.begin(), allowed_states.end(), device_state) != allowed_states.end()) {
            icon = board.GetNetworkStateIcon();
            if (network_label_ != nullptr && icon != nullptr && network_icon_ != icon) {
                DisplayLockGuard lock(this);
                network_icon_ = icon;
                lv_label_set_text(network_label_, network_icon_);
                lv_label_set_text(network_label_2, network_icon_);
            }
            // if (network_label_2 != nullptr && icon != nullptr && network_icon_ != icon) {
            //     DisplayLockGuard lock(this);
            //     network_icon_ = icon;
            //     ESP_LOGI(TAG, "------network_label_2------");
            //     lv_label_set_text(network_label_2, network_icon_);
            // }
        }
    }

    esp_pm_lock_release(pm_lock_);
}


void Display::SetEmotion(const char* emotion) {
    struct Emotion {
        const char* icon;
        const char* text;
    };

    static const std::vector<Emotion> emotions = {
        {FONT_AWESOME_EMOJI_NEUTRAL, "neutral"},
        {FONT_AWESOME_EMOJI_HAPPY, "happy"},
        {FONT_AWESOME_EMOJI_LAUGHING, "laughing"},
        {FONT_AWESOME_EMOJI_FUNNY, "funny"},
        {FONT_AWESOME_EMOJI_SAD, "sad"},
        {FONT_AWESOME_EMOJI_ANGRY, "angry"},
        {FONT_AWESOME_EMOJI_CRYING, "crying"},
        {FONT_AWESOME_EMOJI_LOVING, "loving"},
        {FONT_AWESOME_EMOJI_EMBARRASSED, "embarrassed"},
        {FONT_AWESOME_EMOJI_SURPRISED, "surprised"},
        {FONT_AWESOME_EMOJI_SHOCKED, "shocked"},
        {FONT_AWESOME_EMOJI_THINKING, "thinking"},
        {FONT_AWESOME_EMOJI_WINKING, "winking"},
        {FONT_AWESOME_EMOJI_COOL, "cool"},
        {FONT_AWESOME_EMOJI_RELAXED, "relaxed"},
        {FONT_AWESOME_EMOJI_DELICIOUS, "delicious"},
        {FONT_AWESOME_EMOJI_KISSY, "kissy"},
        {FONT_AWESOME_EMOJI_CONFIDENT, "confident"},
        {FONT_AWESOME_EMOJI_SLEEPY, "sleepy"},
        {FONT_AWESOME_EMOJI_SILLY, "silly"},
        {FONT_AWESOME_EMOJI_CONFUSED, "confused"}
    };
    
    // 查找匹配的表情
    std::string_view emotion_view(emotion);
    auto it = std::find_if(emotions.begin(), emotions.end(),
        [&emotion_view](const Emotion& e) { return e.text == emotion_view; });
    
    
    if (emotion_label_ == nullptr) {
        return;
    }
    DisplayLockGuard lock(this);
    // 如果找到匹配的表情就显示对应图标，否则显示默认的neutral表情
    if (it != emotions.end()) {
        lv_label_set_text(emotion_label_, it->icon);
    } else {
        lv_label_set_text(emotion_label_, FONT_AWESOME_EMOJI_NEUTRAL);
    }
}

void Display::SetIcon(const char* icon) {
    DisplayLockGuard lock(this);
    if (emotion_label_ == nullptr) {
        return;
    }
    lv_label_set_text(emotion_label_, icon);
}

bool Display::SetPreviewImage(const lv_img_dsc_t* image) {
    // Do nothing
    return false;
}
bool Display::SetMusicImage(const lv_img_dsc_t* image) {
    // Do nothing
    return false;
}

void Display::SetChatMessage(const char* role, const char* content) {
    DisplayLockGuard lock(this);
    if (chat_message_label_ == nullptr) {
        return;
    }
    lv_label_set_text(chat_message_label_, content);
}
void Display::SetLyricMessage(const char* role,const int index, const char* content) {
    
    // if (lyrics_label_1_ == nullptr) {
    //     return;
    // }
    DisplayLockGuard lock(this);
    switch (index)
    {
    case 1:
        /* code */
        lv_label_set_text(lyrics_label_1_, content);
        break;
    case 2:
        /* code */
        lv_label_set_text(lyrics_label_2_, content);
        break;
    case 3:
        /* code */
        lv_label_set_text(lyrics_label_3_, content);
        break;
    case 4:
        /* code */
        lv_label_set_text(lyrics_label_4_, content);
        break;
    default:
        break;
    }
    
}

void Display::SetMusicInfo(const char* song_name) {
    // 默认实现：对于非微信模式，将歌名显示在聊天消息标签中
    DisplayLockGuard lock(this);
    if (chat_message_label_ == nullptr) {
        return;
    }
    if (song_name != nullptr && strlen(song_name) > 0) {
        std::string music_text = "";
        music_text += song_name;
        lv_label_set_text(chat_message_label_, music_text.c_str());
        lv_label_set_text(lyrics_label_2_, music_text.c_str());
        lv_label_set_text(music_name_labal_, music_text.c_str());
    } else {
        lv_label_set_text(lyrics_label_2_, "");
        lv_label_set_text(chat_message_label_, "");
        lv_label_set_text(music_name_labal_,"");
    }
}

void Display::SetTheme(const std::string& theme_name) {
    current_theme_name_ = theme_name;
    Settings settings("display", true);
    settings.SetString("theme", theme_name);
}

void Display::SetPowerSaveMode(bool on) {
    if (on) {
        SetChatMessage("system", "");
        SetEmotion("sleepy");
    } else {
        SetChatMessage("system", "");
        SetEmotion("neutral");
    }
}