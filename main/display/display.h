#ifndef DISPLAY_H
#define DISPLAY_H

#include <lvgl.h>
#include <esp_timer.h>
#include <esp_log.h>
#include <esp_pm.h>

#include <string>
#include <chrono>

LV_FONT_DECLARE(font_puhui_20_4);
struct DisplayFonts {
    const lv_font_t* text_font = nullptr;
    const lv_font_t* icon_font = nullptr;
    const lv_font_t* emoji_font = nullptr;
};

class Display {
public:
    Display();
    virtual ~Display();

    virtual void SetStatus(const char* status);
    virtual void ShowNotification(const char* notification, int duration_ms = 3000);
    virtual void ShowNotification(const std::string &notification, int duration_ms = 3000);
    virtual void SetEmotion(const char* emotion);
    virtual void SetChatMessage(const char* role, const char* content);
    virtual void SetLyricMessage(const char* role,const int index, const char* content);
    virtual void SetMusicInfo(const char* song_name);
    virtual void SetArtistInfo(const char* artist){};
    virtual void SetIcon(const char* icon);
    virtual bool SetPreviewImage(const lv_img_dsc_t* image);
    virtual bool SetMusicImage(const lv_img_dsc_t* image);//显示音乐图片
    virtual void SetTheme(const std::string& theme_name);
    virtual std::string GetTheme() { return current_theme_name_; }
    virtual void UpdateStatusBar(bool update_all = false);
    virtual void SetPowerSaveMode(bool on);
    virtual void start() {}
    virtual void clearScreen() {}  // 清除FFT显示，默认为空实现
    virtual void stopFft() {}      // 停止FFT显示，默认为空实现
    lv_obj_t* getScreensaver() { return screensaver;}
    inline int width() const { return width_; }
    inline int height() const { return height_; }
    void setAddress(std::string add){address_=add;}
    std::string getAddress(){return address_;}
    virtual void UpdataDisChange(); //更新音乐相关显示
    virtual void TriggerLyricScroll(){};
    virtual void CreateLyricScrollAnimation(){};
    virtual void OnLyricScrollComplete(){};
    virtual void RearrangeLyricLabels(){};
    virtual void RearrangeLabels(lv_obj_t *obj, const char *text){};
    void setSdPlay(bool state) {play_sd_music = state;}//是否是播放SD卡音乐
protected:
    int width_ = 0;
    int height_ = 0;
    int update_time=0;
    esp_pm_lock_handle_t pm_lock_ = nullptr;
    lv_display_t *display_ = nullptr;

    lv_obj_t *emotion_label_ = nullptr;
    lv_obj_t *network_label_ = nullptr;
    lv_obj_t *status_label_ = nullptr;
    lv_obj_t *notification_label_ = nullptr;
    lv_obj_t *mute_label_ = nullptr;
    lv_obj_t *battery_label_ = nullptr;
    lv_obj_t *battery_number_label_ = nullptr;
    lv_obj_t *battery_charging_ = nullptr;
    lv_obj_t* chat_message_label_ = nullptr;
    lv_obj_t* low_battery_popup_ = nullptr;
    lv_obj_t* low_battery_label_ = nullptr;
    lv_obj_t* screensaver = nullptr;
    lv_obj_t* data_time = nullptr;
    lv_obj_t* long_time = nullptr;
    lv_obj_t* status_bar_2 = nullptr;
    lv_obj_t* network_label_2 = nullptr;
    lv_obj_t* battery_label_2 = nullptr;
    lv_obj_t* mute_label_2 = nullptr;
    lv_obj_t* adress_label = nullptr;
    lv_obj_t* weather_label_ = nullptr;
    lv_obj_t* preview_image_ = nullptr;

     // 动画相关变量
    lv_anim_t lyric_anim_1_, lyric_anim_2_, lyric_anim_3_, lyric_anim_4_;
    bool is_animating_ = false;
    bool play_sd_music = false; //监控是否播放sd中的歌曲
    lv_obj_t* music_name_ = nullptr;//频谱显示歌名
    lv_obj_t* music_name_labal_ = nullptr;
    lv_obj_t* artist_name_ = nullptr;//频谱显示歌手名
    lv_obj_t* artist_name_labal_ = nullptr;

    lv_obj_t* music_image_ = nullptr;
    lv_obj_t* sd_music_image_ = nullptr;
    lv_obj_t* lyrics_box = nullptr;
    lv_obj_t* lyrics_label_1_ = nullptr;//音乐歌词显示
    lv_obj_t* lyrics_label_2_ = nullptr;
    lv_obj_t* lyrics_label_3_ = nullptr;
    lv_obj_t* lyrics_label_4_ = nullptr;
    lv_obj_t* music_time_ = nullptr;//音乐播放时长
    int music_time=0;//计算音乐播放时长
    //lv_style_t style[4];
    const char* battery_icon_ = nullptr;
    const char* network_icon_ = nullptr;
    bool muted_ = false;
    std::string address_;
    std::string current_theme_name_;
    bool chargings[5];//存储5个相邻的充电电平变化
    int charging_index = 0;//
    std::chrono::system_clock::time_point last_status_update_time_;
    esp_timer_handle_t notification_timer_ = nullptr;

    friend class DisplayLockGuard;
    virtual bool Lock(int timeout_ms = 0) = 0;
    virtual void Unlock() = 0;
};


class DisplayLockGuard {
public:
    DisplayLockGuard(Display *display) : display_(display) {
        if (!display_->Lock(30000)) {
            ESP_LOGE("Display", "Failed to lock display");
        }
    }
    ~DisplayLockGuard() {
        display_->Unlock();
    }

private:
    Display *display_;
};

class NoDisplay : public Display {
private:
    virtual bool Lock(int timeout_ms = 0) override {
        return true;
    }
    virtual void Unlock() override {}
};


#endif
