#pragma once

#include "esp_simplefoc.h"
#include "driver/i2c_master.h"

namespace foc::idf {

/// AS5600 到 SimpleFOC Sensor 的适配，仅允许任务上下文调用。
/// BSP 拥有 I2C 总线，本对象拥有设备句柄；销毁设备后才能释放总线。
class CheckedAS5600 : public Sensor
{
public:
    ~CheckedAS5600();
    CheckedAS5600() = default;
    CheckedAS5600(const CheckedAS5600&) = delete;
    CheckedAS5600& operator=(const CheckedAS5600&) = delete;

    /// 按轴编号借用 BSP 总线并添加设备，检查磁场；每个对象仅初始化一次。
    bool begin(unsigned axis);
    bool verify_magnet(); ///< 启动前及周期性检查；失败锁存 unhealthy 并关闭共享使能。

    /// 返回单圈角度 [0, 2π)，单位 rad。读取失败时关使能并保留最后有效角度，
    /// 防止错误值被当成角度突变；调用方仍必须检查 healthy() 并停止控制。
    float getSensorAngle() override;

    bool healthy() const
    {
        return healthy_;
    }

private:
    bool read(uint8_t reg, uint8_t *out, size_t length);
    i2c_master_dev_handle_t dev_ = nullptr;
    float last_angle_ = 0;
    bool healthy_ = false;
    unsigned reads_ = 0;
};

} // namespace foc::idf
