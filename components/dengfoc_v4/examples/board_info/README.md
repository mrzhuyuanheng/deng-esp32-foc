# BSP-only board information

激活外部ESP-IDF 5.5.x环境，进入本目录运行 `idf.py build flash monitor`。
需要指定串口时用 `idf.py -p COM5 build flash monitor`，替换为实际端口。

这是独立C工程，只依赖上两级的dengfoc_v4组件和ESP-IDF。
它打印板级引脚，并初始化/释放两个I2C控制器；不探测AS5600，不运行FOC，
不初始化PWM/ADC，不开启电机电源使能。退出monitor使用Ctrl+]。
