默认选择“赛博AI SPK S3”版型

运行idf.py menuconfig
(Top) → Xiaozhi Assistant:
[*]Enable Alarm  --->启用闹钟

启用FAT文件（播放SD卡中音乐）：
在正常情况下中文无法显示
(Top) → Component config → FAT Filesystem support → Long filename support     
选择 Long filename support in heap 启用了长文件名支持
(Top) → Component config → FAT Filesystem support → OEM Code Page  
    (X) Simplified Chinese (DBCS) (CP936)       选择OEM CP 936  或Simplified Chinese (DBCS) (CP936)（如果可用） - 简体中文
(Top) → Component config → FAT Filesystem support → API character encoding  
    (X) API uses UTF-8 encoding   选择UTF-8