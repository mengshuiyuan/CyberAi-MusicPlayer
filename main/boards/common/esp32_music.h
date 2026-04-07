#ifndef ESP32_MUSIC_H
#define ESP32_MUSIC_H

#include <string>
#include <thread>
#include <atomic>
#include <queue>
#include <mutex>
#include <condition_variable>
#include <vector>
#include <lvgl.h>
#include "music.h"

// MP3解码器支持
extern "C" {
#include "mp3dec.h"
}

// 音频数据块结构
struct AudioChunk {
    uint8_t* data;
    size_t size;
    
    AudioChunk() : data(nullptr), size(0) {}
    AudioChunk(uint8_t* d, size_t s) : data(d), size(s) {}
};

std::string detect_image_format(const uint8_t* data, size_t size);
// 封面图片结构
// struct CoverImage {
//     uint8_t* data;          // 压缩后的图片数据
//     size_t size;            // 图片数据大小
//     int width;              // 图片宽度
//     int height;             // 图片高度
    
//     CoverImage() : data(nullptr), size(0), width(0), height(0) {}
// };

class Esp32Music : public Music {

private:
    std::string last_downloaded_data_;
    std::string current_music_url_;
    std::string current_song_name_;
    std::string current_cover_url_;
    std::string music_artist_;

    bool song_name_displayed_;

    // 新增时间跟踪变量
    int total_duration_ms_ = 0;           // 音乐总时长
    //int64_t current_play_time_ms_ = 0;        // 当前播放时间
    //int64_t last_frame_time_ms_ = 0;          // 上一帧时间
    //uint32_t total_frames_decoded_ = 0;       // 总解码帧数
    std::chrono::steady_clock::time_point playback_start_time_; // 播放开始时间

    //封面图像
    //CoverImage cover_image_;
    std::mutex cover_mutex_;
    std::atomic<bool> is_cover_running_;
    std::thread cover_thread_;
    
    // 歌词相关
    std::string current_lyric_url_;
    std::vector<std::pair<int, std::string>> lyrics_;  // 时间戳和歌词文本
    std::mutex lyrics_mutex_;  // 保护lyrics_数组的互斥锁
    std::atomic<int> current_lyric_index_;
    std::thread lyric_thread_;
    std::atomic<bool> is_lyric_running_;
    
    std::atomic<DisplayMode> display_mode_;
    std::atomic<bool> is_playing_;
    std::atomic<bool> is_downloading_;
    //std::atomic<bool> is_cover_running_;
    std::thread play_thread_;
    std::thread download_thread_;
    //std::thread cover_thread_;
    int64_t current_play_time_ms_;  // 当前播放时间(毫秒)
    int64_t last_frame_time_ms_;    // 上一帧的时间戳
    int total_frames_decoded_;      // 已解码的帧数
    

    // 音频缓冲区
    std::queue<AudioChunk> audio_buffer_;
    std::mutex buffer_mutex_;
    std::condition_variable buffer_cv_;
    size_t buffer_size_;
    static constexpr size_t MAX_BUFFER_SIZE = 256 * 1024;  // 256KB缓冲区（降低以减少brownout风险）
    static constexpr size_t MIN_BUFFER_SIZE = 32 * 1024;   // 32KB最小播放缓冲（降低以减少brownout风险）
    
    //音频断点续传
    bool is_playback_completed_; 
    size_t resume_position_;      // 恢复位置
    bool should_resume_;          // 是否需要恢复
    std::string last_valid_url_;  // 最后一个有效的URL
    std::vector<AudioChunk> backup_buffer_;  // 备份缓冲区
    std::mutex backup_mutex_;
    void BackupAudioBuffer();
    void RestoreAudioBuffer();
    void HandleStreamRecovery();


    // MP3解码器相关
    HMP3Decoder mp3_decoder_;
    MP3FrameInfo mp3_frame_info_;
    bool mp3_decoder_initialized_;
    
    // 私有方法
    void DownloadAudioStream(const std::string& music_url, size_t start_position = 0);
    void PlayAudioStream();
    void ClearAudioBuffer();
    bool InitializeMp3Decoder();
    void CleanupMp3Decoder();
    void ResetSampleRate();  // 重置采样率到原始值
    
    // 歌词相关私有方法
    bool DownloadLyrics(const std::string& lyric_url);
    bool ParseLyrics(const std::string& lyric_content);
    void LyricDisplayThread();
    void CleanupLyrics();
    void UpdateLyricDisplay(int64_t current_time_ms);

    // 封面图片相关私有方法
    void DownloadAndDisplayCover();
    bool ProcessCoverImageWithFallback(const uint8_t* jpeg_data, size_t jpeg_size);
    bool ProcessCoverImage(const uint8_t* image_data, size_t image_size);
    bool ProcessCoverImageSafe(const uint8_t* jpeg_data, size_t jpeg_size);
    void CleanupCoverImage();
    bool DisplayCoverImage();

    // ID3标签处理
    size_t SkipId3Tag(uint8_t* data, size_t size);

    int16_t* final_pcm_data_fft = nullptr;

public:
    Esp32Music();
    ~Esp32Music();
    lv_img_dsc_t preview_image;
    virtual bool Download(const std::string& song_name, const std::string& artist_name) override;
  
    virtual std::string GetDownloadResult() override;
    
    // 新增方法
    virtual bool StartStreaming(const std::string& music_url) override;
    virtual bool StopStreaming() override;  // 停止流式播放
    virtual size_t GetBufferSize() const override { return buffer_size_; }
    virtual bool IsDownloading() const override { return is_downloading_; }
    virtual int16_t* GetAudioData() override { return final_pcm_data_fft; }

    // 播放本地文件
    bool PlayLocalFile(const std::string& file_path);
    void FileReadingTask(const std::string& file_path);


    // 显示模式控制方法
    void SetDisplayMode(DisplayMode mode);
    virtual DisplayMode GetDisplayMode() const { return display_mode_.load(); }
    bool MusicPlaying(){return is_playing_;}
    void ScaleImageToTargetSize(uint16_t* src_pixels, int src_w, int src_h,
        uint16_t* dst_pixels, int dst_w, int dst_h);
    //设置播放时间
    virtual int GetTotalDuration() const { return total_duration_ms_; }
    int64_t GetCurrentPlayTime() const { return current_play_time_ms_; }
    float GetPlaybackProgress() const; // 播放进度 0.0 - 1.0
    std::string GetFormattedTime() const; // 格式化时间显示
    std::string GetFormattedProgress() const; // 格式化进度显示
    // 封面图片获取方法
    //const CoverImage& GetCoverImage() const { return cover_image_; }
    //bool HasCoverImage() const { return cover_image_.data != nullptr && cover_image_.size > 0; }
};

#endif // ESP32_MUSIC_H
