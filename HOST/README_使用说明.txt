BMP/BME 温湿度姿态波形上位机 V1.1
===================================

一、这个软件能做什么？
------------------
这个上位机可以通过电脑串口接收 STM32F407VET6 发来的数据，并实时画出：

1. 温度 TEMP
2. 湿度 HUM
3. Pitch 偏转角
4. Roll 偏转角
5. Yaw 偏转角
6. 报警状态 ALARM

界面包含：串口选择、波特率选择、打开/关闭串口、接收区、发送区、实时数据显示、波形显示、保存 CSV、测试假数据。

二、电脑需要安装什么？
------------------
需要 Python 3.9 或更高版本。

安装依赖：

    python -m pip install -r requirements.txt

或者手动安装：

    python -m pip install pyserial matplotlib

三、怎么运行？
------------
双击 run_app.bat

或者在命令行运行：

    python BMP_SerialScope_App.py

四、STM32 应该发送什么格式？
-------------------------
推荐 STM32 每隔 100ms 到 500ms 发送一行数据：

    TEMP=25.34,HUM=60.12,PITCH=1.23,ROLL=-0.45,YAW=89.00,ALARM=0

注意：每一行最后一定要带 
。

也兼容 CSV 格式：

    25.34,60.12,1.23,-0.45,89.00,0

顺序是：温度,湿度,Pitch,Roll,Yaw,报警。

五、STM32 和电脑怎么接线？
----------------------
如果你用的是 USB 转 TTL：

    STM32 PA9  -> USB转TTL RX
    STM32 PA10 -> USB转TTL TX
    STM32 GND  -> USB转TTL GND

如果 STM32 只向电脑发送数据，可以只接：

    STM32 PA9  -> USB转TTL RX
    STM32 GND  -> USB转TTL GND

六、怎么打包成 exe？
-----------------
先安装 pyinstaller：

    python -m pip install pyinstaller

然后双击：

    build_exe.bat

生成的 exe 在 dist 文件夹里面。

七、常见问题
-----------
1. 打不开串口：检查串口号是否被串口助手占用，一个串口不能同时被两个软件打开。
2. 收不到数据：检查 PA9 是否接到 USB转TTL 的 RX，检查 GND 是否共地，检查波特率是否一致。
3. 接收区有乱码：确认 STM32 发的是 ASCII 文本，编码可尝试 UTF-8 或 GBK。
4. 波形不动：接收区有数据不代表格式能解析，建议先用推荐格式发送。



V1.1 更新：
---------
现在已经兼容你当前串口打印的两行格式：

    MPU6050 READ OK: Pitch=-11.03 Roll=1.20 Yaw=-7.69
    BME280 READ OK: T=26.62C H=48.34% P=998.72hPa

所以即使不改 STM32 发送格式，也可以直接画温度、湿度、Pitch、Roll、Yaw 波形。
BME280 里的 P 是气压 Pressure，当前版本暂时不画气压。
