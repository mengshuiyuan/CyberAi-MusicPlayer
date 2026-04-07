# 功能说明
## 主要功能
### 1. 添加闹钟
- **功能**: 添加一个新的闹钟，最多支持10个闹钟。
- **参数**:
  - `year`: 年份
  - `month`: 月份 (1-12)
  - `day`: 日期 (1-31)
  - `hour`: 小时 (0-23)
  - `minute`: 分钟 (0-59)
  - `repeat`: 重复类型（一次性、每天、每周、工作日）
  - `week_mask`: 周掩码（仅适用于每周类型）
  - `label`: 闹钟标签
  - `timestamp`: UNIX时间戳（仅适用于一次性闹钟）

### 2. 删除闹钟
- **功能**: 根据闹钟ID删除指定的闹钟。
- **参数**: `id` - 要删除的闹钟ID。

### 3. 更新闹钟
- **功能**: 修改已存在的闹钟的属性。
- **参数**: 包含闹钟ID及其他属性的闹钟对象。

### 4. 查询闹钟
- **功能**: 根据ID查询特定的闹钟信息。
- **返回**: 返回对应的闹钟对象，如果未找到则返回空。

### 5. 列出所有闹钟
- **功能**: 获取当前所有闹钟的列表。

### 6. 处理语音命令(暂未完善)
- **功能**: 支持通过语音命令来取消、暂停或延迟闹钟。
- **支持的命令**:
  - 取消闹钟
  - 暂停闹钟
  - 延迟5分钟
  - 延迟10分钟

### 7. 提醒任务
- **功能**: 在闹钟触发时发送提醒，最多支持5次提醒。

### 8. 状态文本
- **功能**: 获取闹钟的状态文本和语音提示文本。

## 注意事项
- 闹钟总数上限为10个，超出将无法添加。
- 一次性闹钟在触发后会被自动删除。
## 使用方法
在需要使用闹钟功能板级初始化代码中添加头文件包含：
```cpp
#ifdef CONFIG_USE_ALARM
#include "alarm/alarm_manager.h"
#endif
```
添加外部函数声明：
```cpp
extern void RegisterAlarmMcpTools();
```
添加物联网能力：
```cpp
#elif CONFIG_IOT_PROTOCOL_MCP
        static LampController lamp(LAMP_GPIO);
        #ifdef CONFIG_USE_ALARM
        AlarmManager::GetInstance().LoadFromNVS();
        RegisterAlarmMcpTools();
        #endif
#endif
```

