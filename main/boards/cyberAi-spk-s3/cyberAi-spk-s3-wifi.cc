#include "driver/gpio.h"
#include "hal/gpio_types.h"
#include "wifi_board.h"
#include "codecs/no_audio_codec.h"
#include "codecs/es8311_audio_codec.h"
#include "display/lcd_display.h"
#include "system_reset.h"
#include "application.h"
#include "button.h"
#include "config.h"
#include "mcp_server.h"
#include "ws2812b_controller.h"
#include "boards/common/adc_battery_monitor.h"
#include <wifi_station.h>
#include <esp_log.h>
#include <driver/i2c_master.h>
#include <esp_lcd_panel_vendor.h>
#include <esp_lcd_panel_io.h>
#include <esp_lcd_panel_ops.h>
#include <driver/spi_common.h>
#include "esp_vfs_fat.h"
#include "sdmmc_cmd.h"//SD卡相关头文件
#include "driver/sdmmc_host.h"
#include "alarm_manager.h"

#include "assets/lang_config.h"
// 声明外部函数和变量
extern void RegisterAlarmMcpTools();

#include "esp_lcd_nv3022b.h"
static const nv3022b_lcd_init_cmd_t nv3030b_lcd_init_cmds[] = {
    // 1. 进入私有寄存器模式
    {0xFD, (uint8_t[]){0x06, 0x08}, 2, 0},
    
    //{0x51, (uint8_t[]){0xFF}, 1, 0},  // 设置最大亮度
    // 2. 电源和电压设置(1)
    {0x61, (uint8_t[]){0x07, 0x04}, 2, 0},      // DVDD设置
    {0x62, (uint8_t[]){0x00, 0x44, 0x45}, 3, 0}, // 偏置电流设置
    {0x63, (uint8_t[]){0x41, 0x07, 0x12, 0x12}, 4, 0}, // VGL设置
    {0x64, (uint8_t[]){0x37}, 1, 0},             // VGH设置
    {0x65, (uint8_t[]){0x09, 0x10, 0x21}, 3, 0}, // VSP设置
    {0x66, (uint8_t[]){0x09, 0x10, 0x21}, 3, 0}, // VSN设置
    {0x67, (uint8_t[]){0x20, 0x40}, 2, 0},       // 泵时钟选择
    {0x68, (uint8_t[]){0x90, 0x4C, 0x7C, 0x66}, 4, 0}, // Gamma参考电压
    
    // 3. 显示时序控制
    {0xB1, (uint8_t[]){0x0F, 0x08, 0x01}, 3, 0}, // 帧率控制
    {0xB4, (uint8_t[]){0x01}, 1, 0},             // 显示极性控制(1-dot反转)
    {0xB5, (uint8_t[]){0x02, 0x02, 0x0A, 0x14}, 4, 0}, // 消隐控制
    {0xB6, (uint8_t[]){0x04, 0x01, 0x9F, 0x00, 0x02}, 5, 0}, // 显示功能控制

    {0xE0, (uint8_t[]){0x01, 0x03, 0x0D, 0x0E, 0x0E, 0x0C, 0x15, 0x19}, 8, 0}, // 正Gamma
    {0xE1, (uint8_t[]){0x00, 0x57}, 2, 0},      // Gamma控制1
    {0xE2, (uint8_t[]){0x13, 0x00, 0x00, 0x30, 0x33, 0x3F}, 6, 0}, // Gamma控制2
    {0xE3, (uint8_t[]){0x1A, 0x16, 0x0C, 0x0F, 0x0E, 0x0D, 0x02, 0x01}, 8, 0}, // 负Gamma
    {0xE4, (uint8_t[]){0x58, 0x00}, 2, 0},      // Gamma控制3
    {0xE5, (uint8_t[]){0x3F, 0x33, 0x30, 0x00, 0x00, 0x13}, 6, 0}, // Gamma控制4
    {0xE6, (uint8_t[]){0x00, 0xFF}, 2, 0},      // Gamma控制5
    {0xE7, (uint8_t[]){0x01, 0x04, 0x03, 0x03, 0x00, 0x12}, 6, 0}, // Gamma控制6
    {0xE8, (uint8_t[]){0x00, 0x70, 0x00}, 3, 0}, // Gamma控制7
    
    // 5. 其他控制
    {0xEC, (uint8_t[]){0x52}, 1, 0},            // 门驱动时序
    {0xF1, (uint8_t[]){0x01, 0x01, 0x02}, 3, 0}, // 源控制1
    {0xF6, (uint8_t[]){0x09, 0x10, 0x00, 0x00}, 4, 0}, // 接口控制
    
    // 6. 退出私有寄存器模式
    {0xFD, (uint8_t[]){0xFA, 0xFC}, 2, 0},
    
    // 7. 基本显示设置
    {0x3A, (uint8_t[]){0x05}, 1, 0},            // 像素格式(RGB565)
    {0x35, (uint8_t[]){0x00}, 1, 0},            // TE控制(模式1)

    {0x36, (uint8_t[]){0x08}, 1, 0},            //设置横屏或者竖屏显示 0或1为竖屏 2或3为横屏，0->0x08,1->0xC8,2->0x78,3->0xA8
    {0x21, NULL, 0, 0},            // 翻转颜色
    {0x11, NULL, 0, 120},            // 休眠相关的
    {0x29, NULL, 0, 50},            // 开始显示
};

 
#define TAG "CyberAiSpkS3"

LV_FONT_DECLARE(font_puhui_16_4);
LV_FONT_DECLARE(font_awesome_16_4);

class CompactWifiBoardLCD : public WifiBoard {
private:
 
    Button boot_button_;
    LcdDisplay* display_;
    i2c_master_bus_handle_t codec_i2c_bus_;
    // 在板级类中添加成员变量
    AdcBatteryMonitor* adc_battery_monitor_ = nullptr;
    //ADC
    adc_oneshot_unit_handle_t adc1_handle = NULL;
    adc_cali_handle_t adc1_cali_handle = NULL;
    bool do_calibration = false;
    int battery_state = 0;

    /* 音量按钮 ↓ */
    Button volume_up_button_;
    Button volume_down_button_;
    /* 音量按钮 ↑ */

    bool last_charge_state = false;
    uint32_t last_state_change_time = 0;
    const uint32_t STATE_STABLE_TIME = 5000; // 5秒稳定时间
    void InitializeCodecI2c() {
        // Initialize I2C peripheral
        i2c_master_bus_config_t i2c_bus_cfg = {
            .i2c_port = I2C_NUM_1,
            .sda_io_num = AUDIO_CODEC_I2C_SDA_PIN,
            .scl_io_num = AUDIO_CODEC_I2C_SCL_PIN,
            .clk_source = I2C_CLK_SRC_DEFAULT,
            .glitch_ignore_cnt = 7,
            .intr_priority = 0,
            .trans_queue_depth = 0,
            .flags = {
                .enable_internal_pullup = 1,
            },
        };
        ESP_ERROR_CHECK(i2c_new_master_bus(&i2c_bus_cfg, &codec_i2c_bus_));
        //
        //设置电平
        gpio_config_t io_conf = {};
        io_conf.pin_bit_mask = (1ULL << AUDIO_CODEC_PA_PIN);
        io_conf.mode = GPIO_MODE_OUTPUT;
        io_conf.pull_up_en = GPIO_PULLUP_DISABLE;
        io_conf.pull_down_en = GPIO_PULLDOWN_DISABLE;
        io_conf.intr_type = GPIO_INTR_DISABLE;
        gpio_config(&io_conf);
        gpio_set_level(AUDIO_CODEC_PA_PIN, 1);
        vTaskDelay(pdMS_TO_TICKS(10));
        //ESP_LOGI(TAG,"PA_EN 的电平为%d",gpio_get_level(AUDIO_CODEC_PA_PIN));
    }
    void InitializeSpi() {
        spi_bus_config_t buscfg = {};
        buscfg.mosi_io_num = DISPLAY_MOSI_PIN;
        buscfg.miso_io_num = GPIO_NUM_NC;
        buscfg.sclk_io_num = DISPLAY_CLK_PIN;
        buscfg.quadwp_io_num = GPIO_NUM_NC;
        buscfg.quadhd_io_num = GPIO_NUM_NC;
        buscfg.max_transfer_sz = DISPLAY_WIDTH * DISPLAY_HEIGHT * sizeof(uint16_t);
        ESP_ERROR_CHECK(spi_bus_initialize(SPI3_HOST, &buscfg, SPI_DMA_CH_AUTO));
    }

    void InitializeLcdDisplay() {
        esp_lcd_panel_io_handle_t panel_io = nullptr;
        esp_lcd_panel_handle_t panel = nullptr;
        // 液晶屏控制IO初始化
        ESP_LOGD(TAG, "Install panel IO");
        esp_lcd_panel_io_spi_config_t io_config = {};
        io_config.cs_gpio_num = DISPLAY_CS_PIN;
        io_config.dc_gpio_num = DISPLAY_DC_PIN;
        io_config.spi_mode = DISPLAY_SPI_MODE;
        io_config.pclk_hz = 20 * 1000 * 1000;
        io_config.trans_queue_depth = 10;
        io_config.lcd_cmd_bits = 8;
        io_config.lcd_param_bits = 8;
        ESP_ERROR_CHECK(esp_lcd_new_panel_io_spi(SPI3_HOST, &io_config, &panel_io));

        // 初始化液晶屏驱动芯片
        ESP_LOGD(TAG, "Install LCD driver");
        esp_lcd_panel_dev_config_t panel_config = {};
        panel_config.reset_gpio_num = DISPLAY_RST_PIN;
        panel_config.rgb_ele_order = DISPLAY_RGB_ORDER;
        panel_config.bits_per_pixel = 16;
        nv3022b_vendor_config_t nv3030B_vendor_config = {
            // 用于替换驱动组件中的初始化命令及参数
            .init_cmds = nv3030b_lcd_init_cmds,
            .init_cmds_size = sizeof(nv3030b_lcd_init_cmds) / sizeof(nv3022b_lcd_init_cmd_t),
        };
        ESP_ERROR_CHECK(esp_lcd_new_panel_nv3022b(panel_io, &panel_config, &panel));     
        
        esp_lcd_panel_reset(panel);
 

        esp_lcd_panel_init(panel);
        esp_lcd_panel_invert_color(panel, DISPLAY_INVERT_COLOR);
        esp_lcd_panel_swap_xy(panel, DISPLAY_SWAP_XY);
        esp_lcd_panel_mirror(panel, DISPLAY_MIRROR_X, DISPLAY_MIRROR_Y);


        panel_config.vendor_config = &nv3030B_vendor_config;
        display_ = new SpiLcdDisplay(panel_io, panel,
                                    DISPLAY_WIDTH, DISPLAY_HEIGHT, DISPLAY_OFFSET_X, DISPLAY_OFFSET_Y, DISPLAY_MIRROR_X, DISPLAY_MIRROR_Y, DISPLAY_SWAP_XY,
                                    {
                                        .text_font = &font_puhui_16_4,
                                        .icon_font = &font_awesome_16_4,
#if CONFIG_USE_WECHAT_MESSAGE_STYLE
                                        .emoji_font = font_emoji_32_init(),
#else
                                        .emoji_font = DISPLAY_HEIGHT >= 240 ? font_emoji_64_init() : font_emoji_32_init(),
#endif
                                    });
        vTaskDelay(pdMS_TO_TICKS(10));           
        display_->InitLyricAnimations();
    }
        

 
    void InitializeButtons() {
        boot_button_.OnClick([this]() {
            ESP_LOGI(TAG,"---已点击---");
            auto& app = Application::GetInstance();
            if (app.GetDeviceState() == kDeviceStateStarting && !WifiStation::GetInstance().IsConnected()) {
                ResetWifiConfiguration();
            }
            app.ToggleChatState();
        });

        /* 音量按钮 ↓ */
        volume_up_button_.OnClick([this]() {
            ESP_LOGI(TAG,"---已点击---");
            auto codec = GetAudioCodec();
            auto volume = codec->output_volume() + 10;
            if (volume > 100) {
                volume = 100;
            }
            codec->SetOutputVolume(volume);
            GetDisplay()->ShowNotification(Lang::Strings::VOLUME + std::to_string(volume));
        });
        volume_up_button_.OnDoubleClick([this]() {
            ESP_LOGI(TAG,"---已双击---");
            auto codec = GetAudioCodec();
            auto volume = codec->output_volume() + 10;
            if (volume > 100) {
                volume = 100;
            }
            codec->SetOutputVolume(volume);
            GetDisplay()->ShowNotification(Lang::Strings::VOLUME + std::to_string(volume));
        });
        volume_up_button_.OnLongPress([this]() {
            GetAudioCodec()->SetOutputVolume(100);
            GetDisplay()->ShowNotification(Lang::Strings::MAX_VOLUME);
        });
        

        volume_down_button_.OnClick([this]() {
            ESP_LOGI(TAG,"---已点击---");
            auto codec = GetAudioCodec();
            auto volume = codec->output_volume() - 10;
            if (volume < 0) {
                volume = 0;
            }
            codec->SetOutputVolume(volume);
            GetDisplay()->ShowNotification(Lang::Strings::VOLUME + std::to_string(volume));
        });
        volume_down_button_.OnDoubleClick([this]() {
            ESP_LOGI(TAG,"---已双击---");
            auto codec = GetAudioCodec();
            auto volume = codec->output_volume() - 10;
            if (volume < 0) {
                volume = 0;
            }
            codec->SetOutputVolume(volume);
            GetDisplay()->ShowNotification(Lang::Strings::VOLUME + std::to_string(volume));
        });
        volume_down_button_.OnLongPress([this]() {
            GetAudioCodec()->SetOutputVolume(0);
            GetDisplay()->ShowNotification(Lang::Strings::MUTED);
        });

        /* 音量按钮 ↑ */
    }

    // 物联网初始化，添加对 AI 可见设备
    void InitializeTools() {
        static WS2812BController ambient_light(LAMP_GPIO, 1);  // 2个WS2812B LED
        // 启用自动状态控制
        ambient_light.EnableAutoStateControl(true);
    }
    void InitializeADC() {
        adc_oneshot_unit_init_cfg_t init_config1 = {
            .unit_id = ADC_UNIT_1
        };
        ESP_ERROR_CHECK(adc_oneshot_new_unit(&init_config1, &adc1_handle));

        adc_oneshot_chan_cfg_t chan_config = {
            .atten = ADC_ATTEN,
            .bitwidth = ADC_WIDTH,
        };
        ESP_ERROR_CHECK(adc_oneshot_config_channel(adc1_handle, VBAT_ADC_CHANNEL, &chan_config));

        adc_cali_handle_t handle = NULL;
        esp_err_t ret = ESP_FAIL;

#if ADC_CALI_SCHEME_CURVE_FITTING_SUPPORTED
        adc_cali_curve_fitting_config_t cali_config = {
            .unit_id = ADC_UNIT_1,
            .atten = ADC_ATTEN,
            .bitwidth = ADC_WIDTH,
        };
        ret = adc_cali_create_scheme_curve_fitting(&cali_config, &handle);
        if (ret == ESP_OK) {
            do_calibration = true;
            adc1_cali_handle = handle;
            ESP_LOGI(TAG, "ADC Curve Fitting calibration succeeded");
        } else {
            ESP_LOGW(TAG, "ADC calibration failed: %s", esp_err_to_name(ret));
        }
#endif // ADC_CALI_SCHEME_CURVE_FITTING_SUPPORTED
        
        ESP_LOGI(TAG, "ADC initialized with Channel=%d, Atten=%d, Width=%d", VBAT_ADC_CHANNEL, ADC_ATTEN, ADC_WIDTH);
        
        // 测试ADC读取
        int test_raw = 0;
        ESP_ERROR_CHECK(adc_oneshot_read(adc1_handle, VBAT_ADC_CHANNEL, &test_raw));
        ESP_LOGI(TAG, "Initial ADC test read: %d", test_raw);
}

    void InitializeTFCard(){
        
        //获取TF CD电平
        gpio_config_t io_conf = {};
        io_conf.pin_bit_mask = (1ULL << SD_CD);
        io_conf.mode = GPIO_MODE_INPUT;
        io_conf.pull_up_en = GPIO_PULLUP_ENABLE;
        io_conf.pull_down_en = GPIO_PULLDOWN_DISABLE;
        io_conf.intr_type = GPIO_INTR_DISABLE;
        gpio_config(&io_conf);
        if(gpio_get_level(SD_CD) == 1){
            ESP_LOGE(TAG, "------TF card not insert!!!------");
            return;
        }
        esp_err_t ret;

        esp_vfs_fat_sdmmc_mount_config_t mount_config = {
            .format_if_mount_failed = false,   // 如果挂载不成功是否需要格式化SD卡,需要FAT格式
            .max_files = 5, // 允许打开的最大文件数
            .allocation_unit_size = 16 * 1024  // 分配单元大小
        };
        
        sdmmc_card_t *card;
        const char mount_point[] = MOUNT_POINT;
        ESP_LOGI(TAG, "gpio_get_level SD card");
        ESP_LOGI(TAG, "Using SDMMC peripheral");

        sdmmc_host_t host = SDMMC_HOST_DEFAULT(); // SDMMC主机接口配置
        sdmmc_slot_config_t slot_config = SDMMC_SLOT_CONFIG_DEFAULT(); // SDMMC插槽配置
        slot_config.width = 1;  // 设置为1线SD模式
        slot_config.clk = BSP_SD_CLK; 
        slot_config.cmd = BSP_SD_CMD;
        slot_config.d0 = BSP_SD_D0;
        slot_config.flags |= SDMMC_SLOT_FLAG_INTERNAL_PULLUP; // 打开内部上拉电阻

        ESP_LOGI(TAG, "Mounting filesystem");
        ret = esp_vfs_fat_sdmmc_mount(mount_point, &host, &slot_config, &mount_config, &card); // 挂载SD卡

        if (ret != ESP_OK) {  // 如果没有挂载成功
            if (ret == ESP_FAIL) { // 如果挂载失败
                ESP_LOGE(TAG, "Failed to mount filesystem. ");
            } else { // 如果是其它错误 打印错误名称
                ESP_LOGE(TAG, "Failed to initialize the card (%s). ", esp_err_to_name(ret));
            }
            return;
        }
        ESP_LOGI(TAG, "Filesystem mounted"); // 提示挂载成功
        sdmmc_card_print_info(stdout, card); // 终端打印SD卡的一些信息
    }

    void InitializeLAMP()
    {
        //获取电平
        gpio_config_t io_conf = {};
        io_conf.pin_bit_mask = (1ULL << CHRG_PIN);
        io_conf.mode = GPIO_MODE_INPUT;
        io_conf.pull_up_en = GPIO_PULLUP_ENABLE;
        io_conf.pull_down_en = GPIO_PULLDOWN_DISABLE;
        io_conf.intr_type = GPIO_INTR_DISABLE;
        gpio_config(&io_conf);
    }

public:
    CompactWifiBoardLCD() :
        boot_button_(BOOT_BUTTON_GPIO),
        volume_up_button_(VOLUME_UP_BUTTON_GPIO),
        volume_down_button_(VOLUME_DOWN_BUTTON_GPIO) {
            InitializeCodecI2c();//初始化音频I2C
            InitializeSpi();
            InitializeLcdDisplay();
            InitializeButtons();
            InitializeADC();//初始化ADC电量采集
            InitializeTools();
            InitializeTFCard();//实例化SD卡
            InitializeLAMP();//初始化充电监控
            if (DISPLAY_BACKLIGHT_PIN != GPIO_NUM_NC) {
                GetBacklight()->RestoreBrightness();
            }

    #ifdef CONFIG_USE_ALARM
            // 如果启用闹钟功能，则加载NVS存储的闹钟并注册MCP工具
            AlarmManager::GetInstance().LoadFromNVS();
            RegisterAlarmMcpTools();
    #endif
            // 延迟触发地址获取，等待设备完全启动
            //auto& app = Application::GetInstance();
            //vTaskDelay(pdMS_TO_TICKS(10));
            //app.SendMcpMessage("使用:self.address.Get_province_and_city");
            //app.TriggerWakeWord("请你通过工具self.address.Get_province_and_city放在full_address以供后续使用");
            
            
            // app.Schedule([&app]() {
            //     vTaskDelay(pdMS_TO_TICKS(10));
                
            // });
        }

        // virtual AudioCodec* GetAudioCodec() override {
        //     static NoAudioCodecSimplex audio_codec(AUDIO_INPUT_SAMPLE_RATE, AUDIO_OUTPUT_SAMPLE_RATE,
        //         AUDIO_I2S_SPK_GPIO_BCLK, AUDIO_I2S_SPK_GPIO_LRCK, AUDIO_I2S_SPK_GPIO_DOUT, AUDIO_I2S_MIC_GPIO_SCK, AUDIO_I2S_MIC_GPIO_WS, AUDIO_I2S_MIC_GPIO_DIN);
        //     return &audio_codec;
        // }

    virtual AudioCodec* GetAudioCodec() override {
        static Es8311AudioCodec audio_codec(codec_i2c_bus_, I2C_NUM_1, AUDIO_INPUT_SAMPLE_RATE, AUDIO_OUTPUT_SAMPLE_RATE,
            AUDIO_I2S_GPIO_MCLK, AUDIO_I2S_GPIO_BCLK, AUDIO_I2S_GPIO_WS, AUDIO_I2S_GPIO_DOUT, AUDIO_I2S_GPIO_DIN,
            AUDIO_CODEC_PA_PIN, AUDIO_CODEC_ES8311_ADDR);
        return &audio_codec;
    }

    virtual Display* GetDisplay() override {
        return display_;
    }

    virtual Backlight* GetBacklight() override {
        if (DISPLAY_BACKLIGHT_PIN != GPIO_NUM_NC) {
            static PwmBacklight backlight(DISPLAY_BACKLIGHT_PIN, DISPLAY_BACKLIGHT_OUTPUT_INVERT);
            return &backlight;
        }
        return nullptr;
    }
    
    virtual bool GetBatteryLevel(int &level, bool &charging, bool &discharging) override {
        if (!adc1_handle) {
            InitializeADC();
        }

        // 多次采样取平均
        const int samples = 5;
        int total_raw = 0;
        
        for(int i = 0; i < samples; i++) {
            int raw_value = 0;
            ESP_ERROR_CHECK(adc_oneshot_read(adc1_handle, VBAT_ADC_CHANNEL, &raw_value));
            total_raw += raw_value;
            vTaskDelay(pdMS_TO_TICKS(5)); // 采样间隔
        }
        
        int avg_raw = total_raw / samples;
        int voltage = 0;

        if (do_calibration) {
            ESP_ERROR_CHECK(adc_cali_raw_to_voltage(adc1_cali_handle, avg_raw, &voltage));
            voltage = voltage * 2; // 分压补偿
        } else {
            voltage = (avg_raw * 3100 * 2) / 4095;
        }

        // 添加滞回滤波，避免电量频繁跳动
        static int last_voltage = 0;
        static int last_level = 0;
        const int voltage_hysteresis = 20; // 20mV滞回
        
        if(abs(voltage - last_voltage) < voltage_hysteresis && last_voltage != 0) {
            voltage = last_voltage; // 变化太小，保持原值
        }
        
        last_voltage = voltage;

        // 限制电压范围
        voltage = std::max(EMPTY_BATTERY_VOLTAGE, std::min(voltage, FULL_BATTERY_VOLTAGE));
        
        // 计算电量百分比，添加平滑过渡
        int new_level = (voltage - EMPTY_BATTERY_VOLTAGE) * 100 / (FULL_BATTERY_VOLTAGE - EMPTY_BATTERY_VOLTAGE);
        
        // 电量变化平滑处理
        if(abs(new_level - last_level) > 5 && last_level != 0) {
            level = last_level; // 变化太大，保持原电量
        } else {
            level = new_level;
            last_level = level;
        }
        
        level = std::max(0, std::min(level, 100)); // 确保在0-100范围内

        charging = false;
        discharging = true;
        // 完善的充电状态检测逻辑
        /*
        int charging_new = gpio_get_level();
        目前充电芯片：在充电时，CHRG_PIN会不规律输出高低电平；没有在充电是持续低电平；
        
        */
        // 改进的充电状态检测
        const int charging_samples = 5;
        int high_count = 0;
        
        for(int i = 0; i < charging_samples; i++) {
            if(gpio_get_level(CHRG_PIN) == 1) {
                high_count++;
            }
            vTaskDelay(pdMS_TO_TICKS(10));
        }
        
        // 计算高电平比例
        float high_ratio = (float)high_count / charging_samples;
        //ESP_LOGI(TAG, "高电平比例: %.1f%%, 计数: %d/%d", high_ratio * 100, high_count, samples);
        
        // 新的判断逻辑
        bool new_charge_state = last_charge_state; // 默认保持原状态
        
        if (high_ratio == 0.0f) {
            // 完全没有高电平 - 确定未充电
            new_charge_state = false;
        } else if (high_ratio > 0.1f && high_ratio < 0.8f) {
            // 有适当比例的高电平 - 确定充电中
            new_charge_state = true;
        }
        // 其他情况保持原状态
        
        // 状态变化检查
        uint32_t current_time = xTaskGetTickCount();
        if (new_charge_state != last_charge_state) {
            if (current_time - last_state_change_time > pdMS_TO_TICKS(STATE_STABLE_TIME)) {
                // 状态稳定一段时间后才真正改变
                last_charge_state = new_charge_state;
                last_state_change_time = current_time;
                //ESP_LOGI(TAG, "充电状态确认改变: %s", new_charge_state ? "充电中" : "未充电");
            } else {
                //ESP_LOGI(TAG, "状态变化被忽略，等待稳定");
            }
        }
        
        charging = last_charge_state;
        discharging = !last_charge_state;

        // int charging_level = gpio_get_level(CHRG_PIN);
        // //ESP_LOGI(TAG, "充电监控电平：%d", charging_level);
        // if( charging_level== 1)
        // {
        //     charging = true;
        //     discharging = false;

        // }
        // else {
        //     charging = false;
        //     discharging = true;
        // }
        if(level <= 10&&discharging)
        {
            GetBacklight()->SetBrightness(100);
            battery_state=1;
        }
        if(level > 10||charging)
        {
            if(battery_state==1)
            GetBacklight()->SetBrightness(40);
            battery_state=0;
        }
        
        
        // 减少日志频率，避免干扰
        // static uint32_t last_log_time = 0;
        // if(xTaskGetTickCount() - last_log_time > pdMS_TO_TICKS(5000)) { // 5秒记录一次
        //     ESP_LOGI(TAG, "Battery Level: %d%%, Voltage: %d mV, Raw: %d", level, voltage, avg_raw);
        //     last_log_time = xTaskGetTickCount();
        // }
        
        return true;
    }
};

DECLARE_BOARD(CompactWifiBoardLCD);




