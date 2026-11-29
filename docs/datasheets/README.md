# 芯片手册索引

原图用料见 [板级说明](../boards/dengfoc_v4.md)。手册保持原始PDF，来源和校验值见 `manifest.json`。
取得日期：2026-11-29。部分官方站点不可直接下载，使用了器件厂商手册的供应商镜像，并明确标注。

| 器件 | 本地手册 | 来源 | 适用范围/注意 |
|---|---|---|---|
| ESP32-WROOM-32 | [esp32-wroom-32.pdf](esp32-wroom-32.pdf) (46页) | [manufacturer](https://www.espressif.com/sites/default/files/documentation/esp32-wroom-32_datasheet_en.pdf) | 原理图标注的模块系列；实物后缀仍需核对。 |
| ESP32-WROOM-32E/32UE | [esp32-wroom-32e-32ue.pdf](esp32-wroom-32e-32ue.pdf) (52页) | [manufacturer](https://www.espressif.com/sites/default/files/documentation/esp32-wroom-32e_esp32-wroom-32ue_datasheet_en.pdf) | 产品手册出现的模块系列；并不代表检测到了实物型号。 |
| INA240 | [ina240.pdf](ina240.pdf) (39页) | [manufacturer](https://www.ti.com/lit/ds/symlink/ina240.pdf) | 覆盖A1/A2/A3/A4；课程增益50对应A2，需核对模块。 |
| TPS54302 | [tps54302.pdf](tps54302.pdf) (32页) | [manufacturer](https://www.ti.com/lit/ds/symlink/tps54302.pdf) | 对应器件系列资料。 |
| ESP32 | [esp32.pdf](esp32.pdf) (78页) | [manufacturer](https://www.espressif.com/sites/default/files/documentation/esp32_datasheet_en.pdf) | 对应器件系列资料。 |
| AS5600 | [as5600.pdf](as5600.pdf) (43页) | [Seeed mirror](https://raw.githubusercontent.com/SeeedDocument/Grove-12-bit-Magnetic-Rotary-Position-Sensor-AS5600/master/res/Magnetic%20Rotary%20Position%20Sensor%20AS5600%20Datasheet.pdf) | 对应器件系列资料。 |
| WS2812B | [ws2812b.pdf](ws2812b.pdf) (5页) | [Adafruit mirror](https://cdn-shop.adafruit.com/datasheets/WS2812B.pdf) | 系列参考手册；图纸写XL-3528RGBW-WS2812B，封装/修订以实物为准。 |
| BL9342 | [bl9342.pdf](bl9342.pdf) (10页) | [LCSC manufacturer datasheet mirror](https://datasheet.lcsc.com/datasheet/pdf/f7923384011fcd7e512634d5f97e2795.pdf?productCode=C93176) | 对应器件系列资料。 |
| XC6210B332MR | [xc6210.pdf](xc6210.pdf) (27页) | [LCSC manufacturer datasheet mirror](https://datasheet.lcsc.com/datasheet/pdf/a1115f6e8a0c4f10657be7a976aed6df.pdf?productCode=C424705) | 对应器件系列资料。 |
| CH340K | [ch340.pdf](ch340.pdf) (10页) | [LCSC manufacturer datasheet mirror](https://datasheet.lcsc.com/datasheet/pdf/a3b2ca2c7638da2635df3f5b1d90bcc0.pdf?productCode=C968586) | CH340系列手册，正文包含CH340K引脚和专属说明。 |
| FD6287T | [fd6287.pdf](fd6287.pdf) (10页) | [LCSC manufacturer datasheet mirror](https://datasheet.lcsc.com/datasheet/pdf/c198b412301efa60bf929df90740dd37.pdf?productCode=C2688380) | 原理图简写FD6287，取得TSSOP-20版FD6287T手册；上板前核对丝印/封装。 |
| WSD4070DN33 | [wsd4070dn33.pdf](wsd4070dn33.pdf) (7页) | [LCSC manufacturer datasheet mirror](https://datasheet.lcsc.com/datasheet/pdf/9957f1e1c471edafe9ac22ea7536329a.pdf?productCode=C719095) | 原理图仅写WSD4070DN。此为可取得的DN33版本，不能据此认定实物封装或额定电流相同。 |

## 使用范围

FD6287T 的栅极驱动耐压、MOS管的极限参数不等于开发板可用电压/电流；本板仍按产品手册的12–24V供电范围。
WSD4070DN33是后缀未确认的参考资料，不应据此进行替换选型或热设计。
晶体管、二极管、连接器等离散辅料没有逐一收录。
手册和硬件原图版权归原厂/作者；本地资料归档不自动授予GitHub再分发许可。
