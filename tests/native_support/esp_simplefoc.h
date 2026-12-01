#pragma once
#include <functional>
#include <cassert>
#include <cstdlib>
#include <cstdint>
#include <cstddef>
#include <string>
#include <vector>
#include <map>
// 仅供主机测试的原生接口替身，不参与固件构建。
// 记录资源、目标和调用顺序；不计算真实 FOC/PWM 或模拟电流响应。
using i2c_port_t = int;
using gpio_num_t = int;
inline float fake_angle = 0.5f, fake_ia = 0, fake_ib = 0;
inline bool fake_driver_ok = true, fake_calibration_ok = true;
inline int fake_sensor_fail_axis = -1, fake_driver_fail_axis = -1, fake_calibration_fail_axis = -1;
inline int fake_current_fail_axis = -1;
inline unsigned fake_calibrations = 0;
inline bool fake_in_console = false;
inline std::function<void(unsigned)> fake_delay_hook;
inline std::function<void()> fake_calibration_hook;
inline int64_t fake_time_us = 0;
inline std::vector<float> fake_moved_targets;
inline float fake_loop_setpoint = 0;
inline std::vector<int> fake_sensor_ports, fake_current_axes;

struct Sensor
{
    virtual float getSensorAngle() = 0;

    virtual void init()
    {
        getSensorAngle();
    }

    virtual void update()
    {
        getSensorAngle();
    }

    float getAngle()
    {
        return getSensorAngle();
    }

    float getVelocity()
    {
        return 0;
    }
};

class AS5600 : public Sensor
{
public:
    AS5600(i2c_port_t port, gpio_num_t, gpio_num_t) : axis(port)
    {
        fake_sensor_ports.push_back(port);
    }

    void init() override
    {
        Sensor::init();
    }

    float getSensorAngle() override
    {
        assert(!fake_in_console); // 串口任务只能读快照，不能访问 I2C。
        return axis == fake_sensor_fail_axis ? -1 : fake_angle;
    }

    int axis;
};
enum class MotionControlType
{
    torque,
    velocity,
    angle,
    velocity_openloop
};
enum class TorqueControlType
{
    voltage,
    foc_current
};
enum class FOCModulationType
{
    SinePWM,
    SpaceVectorPWM
};

struct FakePID
{
    float P = 0, I = 0, D = 0;
};

struct FakeLPF
{
    float Tf = 0;
};

struct PhaseCurrent_s
{
    float a, b, c;
};

class BLDCDriver3PWM
{
public:
    BLDCDriver3PWM(int, int, int) {}

    float voltage_power_supply = 0, voltage_limit = 0;
    int group = -1;

    int init(int g)
    {
        group = g;
        return fake_driver_ok && g != fake_driver_fail_axis;
    }

    void disable() {}
};

class InlineCurrentSense
{
public:
    InlineCurrentSense(float, float, int a, int) : axis(a == 39 ? 0 : 1)
    {
        fake_current_axes.push_back(axis);
    }

    int axis;
    float offset_ia = 1.65f, offset_ib = 1.65f;

    void linkDriver(BLDCDriver3PWM *) {}

    int init()
    {
        return axis != fake_current_fail_axis;
    }

    PhaseCurrent_s getPhaseCurrents()
    {
        return {fake_ia, fake_ib, 0};
    }
};

struct Stream
{
    virtual ~Stream() = default;

    virtual int available()
    {
        return 0;
    }

    virtual int read()
    {
        return -1;
    }

    virtual size_t write(uint8_t)
    {
        return 1;
    }

    virtual size_t write(const uint8_t *data, size_t size)
    {
        for (size_t i = 0; i < size; ++i) {
            write(data[i]);
        }
        return size;
    }

    void print(const char *s)
    {
        while (*s) {
            write(static_cast<uint8_t>(*s++));
        }
    }

    void println(const char *s)
    {
        print(s);
        write('\n');
    }
};

struct HardwareSerial : Stream
{
    void begin(unsigned long) {}
};

inline HardwareSerial Serial;
inline std::vector<std::pair<char, std::string>> fake_commands;

// 输入是测试预先拆好的命令 ID 和参数；此替身不验证原生串口协议。
enum class VerboseMode
{
    nothing,
    on_request,
    user_friendly,
    machine_readable
};

class Commander
{
public:
    Commander(Stream& stream, char = '\n', bool = false) : com_port(&stream) {}

    Stream *com_port;

    VerboseMode verbose = VerboseMode::user_friendly;
    int decimal_places = 3;

    void scalar(float *v, char *s)
    {
        if (*s && *s != '\n' && *s != '\r') {
            *v = std::strtof(s, nullptr);
        }
    }

    void add(char id, void (*cb)(char *), const char *)
    {
        callbacks[id] = cb;
    }

    void run()
    {
        auto commands = std::move(fake_commands);
        fake_commands.clear();
        for (auto& c : commands) {
            if (callbacks.count(c.first)) {
                callbacks[c.first](c.second.data());
            }
        }
    }

    void run(char *line)
    {
        if (callbacks.count(*line)) {
            callbacks[*line](line + 1);
        }
    }

    std::map<char, void (*)(char *)> callbacks;
};
class BLDCMotor;
inline std::vector<BLDCMotor *> fake_motors;

class BLDCMotor
{
public:
    BLDCMotor(int)
    {
        fake_motors.push_back(this);
    }

    Sensor *sensor = nullptr;
    BLDCDriver3PWM *linked_driver = nullptr;
    InlineCurrentSense *linked_current = nullptr;
    bool enabled = false;
    unsigned phase_updates = 0;
    float voltage_limit = 0, voltage_sensor_align = 0, current_limit = 0, velocity_limit = 0;
    float shaft_angle = 0, shaft_velocity = 0, current_sp = 0, target = 0;
    float target_at_foc = 0;

    struct DQ
    {
        float q = 0, d = 0;
    } current, voltage;

    FakePID PID_velocity, PID_current_q, PID_current_d, P_angle;
    FakeLPF LPF_velocity, LPF_current_q, LPF_current_d;
    MotionControlType controller = MotionControlType::torque;
    TorqueControlType torque_controller = TorqueControlType::voltage;
    FOCModulationType foc_modulation = FOCModulationType::SinePWM;

    void linkDriver(BLDCDriver3PWM *d)
    {
        linked_driver = d;
    }

    void linkSensor(Sensor *s)
    {
        sensor = s;
    }

    void linkCurrentSense(InlineCurrentSense *c)
    {
        linked_current = c;
    }

    int init()
    {
        enabled = true;
        return 1;
    }

    int initFOC()
    {
        ++fake_calibrations;
        if (fake_calibration_hook) {
            fake_calibration_hook();
        }
        shaft_angle = sensor ? sensor->getAngle() : 0;
        return fake_calibration_ok && linked_driver->group != fake_calibration_fail_axis;
    }

    void enable()
    {
        enabled = true;
    }

    void disable()
    {
        assert(linked_driver);
        enabled = false;
    }

    float shaftAngle()
    {
        return shaft_angle;
    }

    void loopFOC()
    {
        assert(!fake_in_console);
        if (sensor) {
            sensor->update();
        }
        if (enabled) {
            ++phase_updates;
            target_at_foc = target;
            fake_loop_setpoint = current_sp;
            current.q = current_sp;
        }
        fake_time_us += 100;
    }

    void move(float v)
    {
        assert(!fake_in_console);
        target = v;
        if (enabled) {
            current_sp = v;
            fake_moved_targets.push_back(v);
        }
    }
};
