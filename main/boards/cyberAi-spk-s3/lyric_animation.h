#ifndef _LYRIT_ANIM_
#define _LYRIT_ANIM_

#include <font_emoji.h>
#include "lvgl.h"
#include "display/lcd_display.h"
#include "board.h"

#define TAG "lyric_animation"

LV_FONT_DECLARE(font_puhui_20_4);

// 前置声明
class LyricAnimManager;

// 静态回调函数声明
static void AnimationCompleteCallback(lv_anim_t* anim);
static void AnimStartCallback(lv_anim_t* anim);
static void OpacityAnimCallback1(void* obj, int32_t value);
static void OpacityAnimCallback2(void* obj, int32_t value);
static void OpacityAnimCallback3(void* obj, int32_t value);
static void OpacityAnimCallback4(void* obj, int32_t value);

struct AnimationConfig {
    int start_val;
    int end_val;
    lv_obj_t* label;
};

class LyricAnimManager {
private:
    lv_obj_t* lyrics_box_;
    lv_obj_t* labels_[4];
    const lv_font_t* font_type_;
    bool is_animating_ = false;
    Display* display;
    AnimationConfig configs[4];
    
    // 添加动画状态跟踪
    struct AnimState {
        lv_anim_t anim_instance;  // 改为 anim_instance
        bool is_running = false;
        int32_t start_y;
        int32_t target_y;
    };
    
    AnimState anim_states_[4];
    uint32_t animation_start_time_ = 0;
    bool pending_completion_ = false;
        
public:
    LyricAnimManager(lv_obj_t* lyrics_box, lv_obj_t* label1, lv_obj_t* label2, lv_obj_t* label3, lv_obj_t* label4, 
                    const lv_font_t *value, Display *display_) 
        : lyrics_box_(lyrics_box), font_type_(value), display(display_) {
        //ESP_LOGI(TAG, "开始构造 LyricAnimManager");
        labels_[0] = label1;
        labels_[1] = label2;
        labels_[2] = label3;
        labels_[3] = label4;
        
        // 正确初始化数组
        configs[0] = {-30, -62, labels_[0]};
        configs[1] = {0, -30, labels_[1]};
        configs[2] = {30, 0, labels_[2]};
        configs[3] = {60, 30, labels_[3]};
        
        // 初始化动画状态
        for (int i = 0; i < 4; i++) {
            anim_states_[i].is_running = false;
        }
        
        //ESP_LOGI(TAG, "标签设置完成");
    }
    
    void StartScrollAnimation() {
        if (is_animating_ || pending_completion_) {
            //ESP_LOGW(TAG, "动画正在进行中或等待完成，跳过此次请求");
            return;
        }
        
        is_animating_ = true;
        pending_completion_ = false;
        animation_start_time_ = lv_tick_get();
        
        SetupAnimations();
    }
    
    bool IsAnimating() const { return is_animating_; }
    
    // 公开给回调函数使用
    void OnAnimationComplete() {
        if (pending_completion_) {
            //ESP_LOGW(TAG, "完成回调已被调用，忽略重复调用");
            return;
        }
        
        pending_completion_ = true;
        //ESP_LOGI(TAG, "动画完成回调触发");
        
        // 确保所有动画状态重置
        for (int i = 0; i < 4; i++) {
            anim_states_[i].is_running = false;
        }
        
        RearrangeLabels();
        is_animating_ = false;
        pending_completion_ = false;
    }
    
    // 公开方法供回调函数访问私有成员
    uint32_t GetAnimationStartTime() const {
        return animation_start_time_;
    }
    
private:
    void SetupAnimations() {
        DisplayLockGuard lock(display);
    
        // 清除所有正在进行的动画
        CleanupAllAnimations();
        
        // 在动画开始前强制同步到正确位置
        ForceSyncLabelPositions();
        
        if (!ValidateLabels()) {
            is_animating_ = false;
            return;
        }
        
        //DebugLabelPositions("动画开始前");
        
        // 使用固定位置，不依赖当前位置
        UpdateConfigsWithFixedPositions();
        
        // 使用实际当前位置作为起始值
        //UpdateConfigsWithCurrentPositions();
        
        for (int i = 0; i < 4; i++) {
            lv_anim_t* anim = &anim_states_[i].anim_instance;  // 使用 anim_instance
            lv_anim_init(anim);
            lv_anim_set_var(anim, configs[i].label);
            lv_anim_set_exec_cb(anim, (lv_anim_exec_xcb_t)lv_obj_set_y);
            lv_anim_set_values(anim, configs[i].start_val, configs[i].end_val);
            lv_anim_set_time(anim, 500);
            lv_anim_set_path_cb(anim, lv_anim_path_ease_out);
            
            // 设置动画为单次执行
            lv_anim_set_repeat_count(anim, 0);
            lv_anim_set_playback_time(anim, 0);
            
            // 设置动画开始和结束回调
            lv_anim_set_start_cb(anim, AnimStartCallback);
            
            if (i == 3) {
                lv_anim_set_ready_cb(anim, AnimationCompleteCallback);
            }
            
            anim->user_data = this;
            anim_states_[i].is_running = true;
            anim_states_[i].start_y = configs[i].start_val;
            anim_states_[i].target_y = configs[i].end_val;
            
            lv_anim_start(anim);
        }

        UpdateOpacityAnimations();
    }
    
    void UpdateConfigsWithCurrentPositions() {
        // 使用标签的当前位置作为动画起始值
        configs[0].start_val = lv_obj_get_y(labels_[0]);
        configs[0].end_val = -62;
        
        configs[1].start_val = lv_obj_get_y(labels_[1]);
        configs[1].end_val = -30;
        
        configs[2].start_val = lv_obj_get_y(labels_[2]);
        configs[2].end_val = 0;
        
        configs[3].start_val = lv_obj_get_y(labels_[3]);
        configs[3].end_val = 30;
    }
    
    void CleanupAllAnimations() {
        for (int i = 0; i < 4; i++) {
            if (anim_states_[i].is_running) {
                lv_anim_del(labels_[i], nullptr);
                anim_states_[i].is_running = false;
            }
            // 强制停止所有可能的动画
            lv_anim_del(labels_[i], (lv_anim_exec_xcb_t)lv_obj_set_y);
            lv_anim_del(labels_[i], nullptr); // 删除所有类型的动画
        }
        
        // 等待一小段时间确保动画完全停止
        vTaskDelay(pdMS_TO_TICKS(1));
    }
    
    bool ValidateLabels() {
        for (int i = 0; i < 4; i++) {
            if (!labels_[i]) {
                //ESP_LOGE(TAG, "标签 %d 未初始化", i);
                return false;
            }
            
            // 检查标签位置是否在合理范围内
            int32_t current_y = lv_obj_get_y(labels_[i]);
            if (current_y < -100 || current_y > 100) {
                //ESP_LOGW(TAG, "标签 %d 位置异常: %d, 重置位置", i, current_y);
                ResetLabelPositions();
                return true;
            }
        }
        return true;
    }
    
    void ResetLabelPositions() {
        lv_obj_set_y(labels_[0], -30);
        lv_obj_set_y(labels_[1], 0);
        lv_obj_set_y(labels_[2], 30);
        lv_obj_set_y(labels_[3], 60);
    }
    
    void DebugLabelPositions(const char* stage) {
        ESP_LOGI(TAG, "[%s] 标签位置: L0=%d, L1=%d, L2=%d, L3=%d", 
                 stage,
                 lv_obj_get_y(labels_[0]),
                 lv_obj_get_y(labels_[1]),
                 lv_obj_get_y(labels_[2]), 
                 lv_obj_get_y(labels_[3]));
    }
    
    void UpdateOpacityAnimations() {
        DisplayLockGuard lock(display);
        
        // 第一行：淡出
        lv_anim_t opacity_anim1;
        lv_anim_init(&opacity_anim1);
        lv_anim_set_var(&opacity_anim1, labels_[0]);
        lv_anim_set_exec_cb(&opacity_anim1, OpacityAnimCallback1);
        lv_anim_set_values(&opacity_anim1, LV_OPA_60, LV_OPA_0);
        lv_anim_set_time(&opacity_anim1, 500);
        lv_anim_set_repeat_count(&opacity_anim1, 0);
        lv_anim_start(&opacity_anim1);
        
        // 第二行：变为第一行样式（半透明）
        lv_anim_t opacity_anim2;
        lv_anim_init(&opacity_anim2);
        lv_anim_set_var(&opacity_anim2, labels_[1]);
        lv_anim_set_exec_cb(&opacity_anim2, OpacityAnimCallback2);
        lv_anim_set_values(&opacity_anim2, LV_OPA_100, LV_OPA_60);
        lv_anim_set_time(&opacity_anim2, 500);
        lv_anim_set_repeat_count(&opacity_anim2, 0);
        lv_anim_start(&opacity_anim2);
        
        // 第三行：变为第二行样式（高亮）
        lv_anim_t opacity_anim3;
        lv_anim_init(&opacity_anim3);
        lv_anim_set_var(&opacity_anim3, labels_[2]);
        lv_anim_set_exec_cb(&opacity_anim3, OpacityAnimCallback3);
        lv_anim_set_values(&opacity_anim3, LV_OPA_60, LV_OPA_100);
        lv_anim_set_time(&opacity_anim3, 500);
        lv_anim_set_repeat_count(&opacity_anim3, 0);
        lv_anim_start(&opacity_anim3);
        
        // 第四行：变为第三行样式（半透明）
        lv_anim_t opacity_anim4;
        lv_anim_init(&opacity_anim4);
        lv_anim_set_var(&opacity_anim4, labels_[3]);
        lv_anim_set_exec_cb(&opacity_anim4, OpacityAnimCallback4);
        lv_anim_set_values(&opacity_anim4, LV_OPA_60, LV_OPA_60);
        lv_anim_set_time(&opacity_anim4, 500);
        lv_anim_set_repeat_count(&opacity_anim4, 0);
        lv_anim_start(&opacity_anim4);
        
        //ESP_LOGI(TAG, "设置透明度动画");
    }
    
    void RearrangeLabels() {
        DisplayLockGuard lock(display);
        
        // 保存当前文本内容
        const char* text2 = lv_label_get_text(labels_[1]);
        const char* text3 = lv_label_get_text(labels_[2]);
        const char* text4 = lv_label_get_text(labels_[3]);
        
        // 先强制停止所有动画
        ForceStopAllAnimationsImmediately();
        
        // 立即重置位置（不依赖动画）
        lv_obj_set_y(labels_[0], -30);
        lv_obj_set_y(labels_[1], 0);
        lv_obj_set_y(labels_[2], 30);
        lv_obj_set_y(labels_[3], 60);
        
        // 然后设置文本
        lv_label_set_text(labels_[0], text2);
        lv_label_set_text(labels_[1], text3);
        lv_label_set_text(labels_[2], text4);
        lv_label_set_text(labels_[3], "");
        
        //ESP_LOGI(TAG, "重置位置完成 - 强制设置");
        //DebugLabelPositions("重置后");
        
        // 重置样式
        ResetStyles();
    }

    void ForceStopAllAnimationsImmediately() {
        for (int i = 0; i < 4; i++) {
            // 立即停止所有动画
            lv_anim_del(labels_[i], nullptr);
            
            // 强制设置最终位置
            switch(i) {
                case 0: lv_obj_set_y(labels_[i], -62); break;
                case 1: lv_obj_set_y(labels_[i], -30); break;
                case 2: lv_obj_set_y(labels_[i], 0); break;
                case 3: lv_obj_set_y(labels_[i], 30); break;
            }
        }
        vTaskDelay(pdMS_TO_TICKS(1)); // 短暂延迟确保生效
    }
    void ResetStyles() {
        DisplayLockGuard lock(display);
        
        // 第一行：半透明，普通字体
        lv_obj_set_style_text_opa(labels_[0], LV_OPA_60, 0);
        lv_obj_set_style_text_font(labels_[0], font_type_, 0);
        lv_obj_set_height(labels_[0], 22);
        
        // 第二行：高亮，大字体
        lv_obj_set_style_text_opa(labels_[1], LV_OPA_100, 0);
        lv_obj_set_style_text_font(labels_[1], &font_puhui_20_4, 0);
        lv_obj_set_height(labels_[1], 26);
        
        // 第三行：半透明，普通字体
        lv_obj_set_style_text_opa(labels_[2], LV_OPA_60, 0);
        lv_obj_set_style_text_font(labels_[2], font_type_, 0);
        lv_obj_set_height(labels_[2], 22);
        
        // 第四行：半透明，普通字体
        lv_obj_set_style_text_opa(labels_[3], LV_OPA_60, 0);
        lv_obj_set_style_text_font(labels_[3], font_type_, 0);
        lv_obj_set_height(labels_[3], 22);
        
        //ESP_LOGI(TAG, "样式重置完成");
    }
    void ForceSyncLabelPositions() {
        lv_obj_set_y(labels_[0], -30);
        lv_obj_set_y(labels_[1], 0);
        lv_obj_set_y(labels_[2], 30);
        lv_obj_set_y(labels_[3], 60);
        vTaskDelay(pdMS_TO_TICKS(2));
    }

    void UpdateConfigsWithFixedPositions() {
        // 总是使用固定的起始位置
        configs[0].start_val = -30;
        configs[0].end_val = -62;
        
        configs[1].start_val = 0;
        configs[1].end_val = -30;
        
        configs[2].start_val = 30;
        configs[2].end_val = 0;
        
        configs[3].start_val = 60;
        configs[3].end_val = 30;
    }
};

// 静态回调函数实现
static void AnimationCompleteCallback(lv_anim_t* anim) {
    if (!anim || !anim->user_data) {
        //ESP_LOGE(TAG, "动画回调参数无效");
        return;
    }
    
    auto manager = static_cast<LyricAnimManager*>(anim->user_data);
    
    // 检查动画是否真的完成了（经过足够时间）
    uint32_t current_time = lv_tick_get();
    if (current_time - manager->GetAnimationStartTime() < 450) {
        //ESP_LOGW(TAG, "动画完成回调触发过早，可能有问题");
    }
    
    manager->OnAnimationComplete();
}

static void AnimStartCallback(lv_anim_t* anim) {
    if (anim && anim->user_data) {
        //ESP_LOGI(TAG, "动画开始执行");
    }
}

static void OpacityAnimCallback1(void* obj, int32_t value) {
    lv_obj_set_style_text_opa(static_cast<lv_obj_t*>(obj), value, 0);
}

static void OpacityAnimCallback2(void* obj, int32_t value) {
    lv_obj_set_style_text_opa(static_cast<lv_obj_t*>(obj), value, 0);
}

static void OpacityAnimCallback3(void* obj, int32_t value) {
    lv_obj_t* label = static_cast<lv_obj_t*>(obj);
    lv_obj_set_style_text_opa(label, value, 0);
    if (value == LV_OPA_100) {
        lv_obj_set_style_text_font(label, &font_puhui_20_4, 0);
        lv_obj_set_height(label, 26);
    }
}

static void OpacityAnimCallback4(void* obj, int32_t value) {
    lv_obj_set_style_text_opa(static_cast<lv_obj_t*>(obj), value, 0);
}

#endif