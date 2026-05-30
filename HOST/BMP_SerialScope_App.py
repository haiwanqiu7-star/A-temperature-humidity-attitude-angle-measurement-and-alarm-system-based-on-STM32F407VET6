# -*- coding: utf-8 -*-
"""
BMP/BME + MPU6050 串口波形上位机
STM32 推荐发送：
TEMP=25.34,HUM=60.12,PITCH=1.23,ROLL=-0.45,YAW=89.00,ALARM=0\r\n
也兼容 CSV：
25.34,60.12,1.23,-0.45,89.00,0\r\n
依赖：python -m pip install pyserial matplotlib
"""

import csv
import time
import math
import re
import threading
import queue
from collections import deque
from datetime import datetime
import tkinter as tk
from tkinter import ttk, messagebox, filedialog

try:
    import serial
    import serial.tools.list_ports
except ImportError:
    serial = None

try:
    from matplotlib import rcParams
    rcParams["font.sans-serif"] = ["Microsoft YaHei", "SimHei", "SimSun", "Arial Unicode MS", "DejaVu Sans"]
    rcParams["axes.unicode_minus"] = False
    from matplotlib.figure import Figure
    from matplotlib.backends.backend_tkagg import FigureCanvasTkAgg
except ImportError:
    Figure = None
    FigureCanvasTkAgg = None

APP_TITLE = "BMP/BME 温湿度姿态波形上位机 V1.1"
FIELDS = ["TEMP", "HUM", "PITCH", "ROLL", "YAW", "ALARM"]
FIELD_CN = {
    "TEMP": "温度(℃)",
    "HUM": "湿度(%)",
    "PITCH": "Pitch(°)",
    "ROLL": "Roll(°)",
    "YAW": "Yaw(°)",
    "ALARM": "报警",
}


def parse_sensor_line(line: str):
    """把 STM32 发来的一行文本解析成 dict。解析失败返回 None。

    V1.1 兼容下面这些格式：
    1) TEMP=25.34,HUM=60.12,PITCH=1.23,ROLL=-0.45,YAW=89.00,ALARM=0
    2) 25.34,60.12,1.23,-0.45,89.00,0
    3) MPU6050 READ OK: Pitch=-11.03 Roll=1.20 Yaw=-7.69
    4) BME280 READ OK: T=26.62C H=48.34% P=998.72hPa
    """
    line = line.strip().replace("\x00", "")
    if not line:
        return None

    result = {}

    alias_map = {
        "TEMP": "TEMP",
        "TEMPERATURE": "TEMP",
        "T": "TEMP",
        "HUM": "HUM",
        "HUMIDITY": "HUM",
        "H": "HUM",
        "PITCH": "PITCH",
        "ROLL": "ROLL",
        "YAW": "YAW",
        "ALARM": "ALARM",
        "ERR": "ALARM",
    }

    # 抓 key=value，value 后面可以跟 C、%、hPa 等单位
    # 例：Pitch=-11.03、T=26.62C、H=48.34%
    pairs = re.findall(r"([A-Za-z]+)\s*=\s*(-?\d+(?:\.\d+)?)", line)
    for key, value in pairs:
        key_upper = key.upper()

        if key_upper == "P":
            # BME280 里面的 P 是气压 Pressure，不是 Pitch，先不画
            continue

        mapped = alias_map.get(key_upper)
        if mapped:
            try:
                result[mapped] = float(value)
            except ValueError:
                pass

    if any(k in result for k in ["TEMP", "HUM", "PITCH", "ROLL", "YAW", "ALARM"]):
        result.setdefault("ALARM", 0.0)
        return result

    # 兼容 CSV 格式：25.34,60.12,1.23,-0.45,89.00,0
    parts = [p.strip() for p in line.split(",")]
    if len(parts) >= 5:
        try:
            nums = [float(p) for p in parts[:6]]
            return {
                "TEMP": nums[0],
                "HUM": nums[1],
                "PITCH": nums[2],
                "ROLL": nums[3],
                "YAW": nums[4],
                "ALARM": nums[5] if len(nums) >= 6 else 0.0,
            }
        except ValueError:
            return None

    return None


class SerialReader(threading.Thread):
    def __init__(self, ser, rx_queue, stop_event):
        super().__init__(daemon=True)
        self.ser = ser
        self.rx_queue = rx_queue
        self.stop_event = stop_event

    def run(self):
        while not self.stop_event.is_set():
            try:
                raw = self.ser.readline()
                if raw:
                    text = raw.decode("utf-8", errors="replace")
                    self.rx_queue.put((time.time(), text))
            except Exception as exc:
                self.rx_queue.put(("ERROR", str(exc)))
                break


class App:
    def __init__(self, root):
        self.root = root
        self.root.title(APP_TITLE)
        self.root.geometry("1180x760")
        self.root.minsize(1000, 650)

        if serial is None or Figure is None:
            messagebox.showerror("缺少依赖", "请先安装：\npython -m pip install pyserial matplotlib")

        self.ser = None
        self.reader = None
        self.stop_event = threading.Event()
        self.rx_queue = queue.Queue()

        self.max_points = 300
        self.start_time = None
        self.x_data = deque(maxlen=self.max_points)
        self.data = {k: deque(maxlen=self.max_points) for k in FIELDS}
        self.csv_rows = []
        self.sample_count = 0

        self.var_port = tk.StringVar()
        self.var_baud = tk.StringVar(value="115200")
        self.var_databits = tk.StringVar(value="8")
        self.var_stopbits = tk.StringVar(value="1")
        self.var_parity = tk.StringVar(value="无")
        self.var_recv_mode = tk.StringVar(value="文本模式")
        self.var_send_mode = tk.StringVar(value="文本模式")
        self.var_encoding = tk.StringVar(value="UTF-8")
        self.var_autoscroll = tk.BooleanVar(value=True)
        self.var_points = tk.IntVar(value=self.max_points)

        self.plot_vars = {k: tk.BooleanVar(value=True) for k in ["TEMP", "HUM", "PITCH", "ROLL", "YAW"]}
        self.latest_vars = {
            "TEMP": tk.StringVar(value="-- ℃"),
            "HUM": tk.StringVar(value="-- %"),
            "PITCH": tk.StringVar(value="-- °"),
            "ROLL": tk.StringVar(value="-- °"),
            "YAW": tk.StringVar(value="-- °"),
            "ALARM": tk.StringVar(value="正常"),
        }
        self.status = tk.StringVar(value="未连接")

        self.build_ui()
        self.refresh_ports()
        self.root.after(50, self.check_queue)
        self.root.after(200, self.update_plot)

    def build_ui(self):
        self.root.columnconfigure(0, weight=1)
        self.root.columnconfigure(1, weight=0)
        self.root.rowconfigure(0, weight=1)

        left = ttk.Frame(self.root, padding=8)
        left.grid(row=0, column=0, sticky="nsew")
        left.columnconfigure(0, weight=1)
        left.rowconfigure(0, weight=3)
        left.rowconfigure(1, weight=2)

        right = ttk.Frame(self.root, padding=(0, 8, 8, 8))
        right.grid(row=0, column=1, sticky="ns")

        # 波形区
        plot_frame = ttk.LabelFrame(left, text="波形显示")
        plot_frame.grid(row=0, column=0, sticky="nsew", pady=(0, 8))
        plot_frame.columnconfigure(0, weight=1)
        plot_frame.rowconfigure(0, weight=1)

        self.fig = Figure(figsize=(8, 4.5), dpi=100)
        self.ax = self.fig.add_subplot(111)
        self.ax.set_xlabel("时间 / s")
        self.ax.set_ylabel("数值")
        self.ax.grid(True)
        self.lines = {}
        for key in ["TEMP", "HUM", "PITCH", "ROLL", "YAW"]:
            line, = self.ax.plot([], [], label=FIELD_CN[key], linewidth=1.5)
            self.lines[key] = line
        self.ax.legend(loc="upper right")
        self.canvas = FigureCanvasTkAgg(self.fig, master=plot_frame)
        self.canvas.get_tk_widget().grid(row=0, column=0, sticky="nsew")

        # 接收/发送区
        bottom = ttk.Frame(left)
        bottom.grid(row=1, column=0, sticky="nsew")
        bottom.columnconfigure(0, weight=1)
        bottom.rowconfigure(0, weight=3)
        bottom.rowconfigure(1, weight=1)

        recv_frame = ttk.LabelFrame(bottom, text="接收区")
        recv_frame.grid(row=0, column=0, sticky="nsew", pady=(0, 8))
        recv_frame.columnconfigure(0, weight=1)
        recv_frame.rowconfigure(0, weight=1)
        self.recv_text = tk.Text(recv_frame, height=8, wrap="none")
        self.recv_text.grid(row=0, column=0, sticky="nsew")
        recv_scroll = ttk.Scrollbar(recv_frame, orient="vertical", command=self.recv_text.yview)
        recv_scroll.grid(row=0, column=1, sticky="ns")
        self.recv_text.configure(yscrollcommand=recv_scroll.set)
        recv_btn = ttk.Frame(recv_frame)
        recv_btn.grid(row=1, column=0, columnspan=2, sticky="ew", pady=(4, 0))
        ttk.Checkbutton(recv_btn, text="自动滚动", variable=self.var_autoscroll).pack(side="left")
        ttk.Button(recv_btn, text="清空接收区", command=lambda: self.recv_text.delete("1.0", "end")).pack(side="right")

        send_frame = ttk.LabelFrame(bottom, text="发送区")
        send_frame.grid(row=1, column=0, sticky="nsew")
        send_frame.columnconfigure(0, weight=1)
        self.send_text = tk.Text(send_frame, height=3, wrap="none")
        self.send_text.grid(row=0, column=0, sticky="ew")
        send_btn = ttk.Frame(send_frame)
        send_btn.grid(row=1, column=0, sticky="ew", pady=(4, 0))
        ttk.Button(send_btn, text="发送", command=self.send_data).pack(side="right", padx=(4, 0))
        ttk.Button(send_btn, text="清空发送区", command=lambda: self.send_text.delete("1.0", "end")).pack(side="right")

        # 右侧配置
        serial_frame = ttk.LabelFrame(right, text="串口配置", padding=8)
        serial_frame.pack(fill="x", pady=(0, 8))
        serial_frame.columnconfigure(1, weight=1)

        self.add_labeled_combo(serial_frame, "串口号", self.var_port, [], 0, readonly=True)
        self.add_labeled_combo(serial_frame, "波特率", self.var_baud, ["9600", "115200", "230400", "460800", "921600"], 1)
        self.add_labeled_combo(serial_frame, "数据位", self.var_databits, ["5", "6", "7", "8"], 2, readonly=True)
        self.add_labeled_combo(serial_frame, "停止位", self.var_stopbits, ["1", "1.5", "2"], 3, readonly=True)
        self.add_labeled_combo(serial_frame, "校验位", self.var_parity, ["无", "奇校验", "偶校验"], 4, readonly=True)

        row_btn = ttk.Frame(serial_frame)
        row_btn.grid(row=5, column=0, columnspan=2, sticky="ew", pady=(8, 0))
        ttk.Button(row_btn, text="刷新串口", command=self.refresh_ports).pack(side="left")
        self.btn_open = ttk.Button(row_btn, text="打开串口", command=self.toggle_serial)
        self.btn_open.pack(side="right")

        recv_cfg = ttk.LabelFrame(right, text="接收区配置", padding=8)
        recv_cfg.pack(fill="x", pady=(0, 8))
        recv_cfg.columnconfigure(1, weight=1)
        self.add_labeled_combo(recv_cfg, "接收模式", self.var_recv_mode, ["文本模式", "HEX模式"], 0, readonly=True)
        self.add_labeled_combo(recv_cfg, "文本编码", self.var_encoding, ["UTF-8", "GBK"], 1, readonly=True)

        send_cfg = ttk.LabelFrame(right, text="发送区配置", padding=8)
        send_cfg.pack(fill="x", pady=(0, 8))
        send_cfg.columnconfigure(1, weight=1)
        self.add_labeled_combo(send_cfg, "发送模式", self.var_send_mode, ["文本模式", "HEX模式"], 0, readonly=True)
        self.add_labeled_combo(send_cfg, "文本编码", self.var_encoding, ["UTF-8", "GBK"], 1, readonly=True)

        data_frame = ttk.LabelFrame(right, text="实时数据", padding=8)
        data_frame.pack(fill="x", pady=(0, 8))
        data_frame.columnconfigure(1, weight=1)
        for i, key in enumerate(FIELDS):
            ttk.Label(data_frame, text=FIELD_CN[key]).grid(row=i, column=0, sticky="w", pady=3)
            ttk.Label(data_frame, textvariable=self.latest_vars[key], width=14).grid(row=i, column=1, sticky="e", pady=3)

        plot_cfg = ttk.LabelFrame(right, text="波形配置", padding=8)
        plot_cfg.pack(fill="x", pady=(0, 8))
        for key in ["TEMP", "HUM", "PITCH", "ROLL", "YAW"]:
            ttk.Checkbutton(plot_cfg, text=FIELD_CN[key], variable=self.plot_vars[key]).pack(anchor="w")
        points = ttk.Frame(plot_cfg)
        points.pack(fill="x", pady=(6, 0))
        ttk.Label(points, text="显示点数").pack(side="left")
        ttk.Spinbox(points, from_=50, to=5000, increment=50, textvariable=self.var_points, width=8, command=self.apply_points).pack(side="right")

        ops = ttk.LabelFrame(right, text="数据操作", padding=8)
        ops.pack(fill="x")
        ttk.Button(ops, text="清空波形", command=self.clear_plot).pack(fill="x", pady=3)
        ttk.Button(ops, text="保存CSV", command=self.save_csv).pack(fill="x", pady=3)
        ttk.Button(ops, text="测试假数据", command=self.inject_test_data).pack(fill="x", pady=3)

        status_bar = ttk.Label(self.root, textvariable=self.status, anchor="w", relief="sunken")
        status_bar.grid(row=1, column=0, columnspan=2, sticky="ew")

    def add_labeled_combo(self, parent, label, variable, values, row, readonly=False):
        ttk.Label(parent, text=label).grid(row=row, column=0, sticky="w", pady=4)
        state = "readonly" if readonly else "normal"
        combo = ttk.Combobox(parent, textvariable=variable, values=values, width=14, state=state)
        combo.grid(row=row, column=1, sticky="ew", pady=4)
        if label == "串口号":
            self.combo_port = combo
        return combo

    def refresh_ports(self):
        if serial is None:
            return
        ports = [p.device for p in serial.tools.list_ports.comports()]
        self.combo_port["values"] = ports
        if ports and not self.var_port.get():
            self.var_port.set(ports[0])
        self.status.set("已刷新串口：" + (", ".join(ports) if ports else "未发现串口"))

    def toggle_serial(self):
        if self.ser and self.ser.is_open:
            self.close_serial()
        else:
            self.open_serial()

    def open_serial(self):
        if serial is None:
            messagebox.showerror("错误", "没有安装 pyserial")
            return
        port = self.var_port.get().strip()
        if not port:
            messagebox.showwarning("提示", "请先选择串口号")
            return
        parity_map = {"无": serial.PARITY_NONE, "奇校验": serial.PARITY_ODD, "偶校验": serial.PARITY_EVEN}
        stopbits_map = {"1": serial.STOPBITS_ONE, "1.5": serial.STOPBITS_ONE_POINT_FIVE, "2": serial.STOPBITS_TWO}
        try:
            self.ser = serial.Serial(
                port=port,
                baudrate=int(self.var_baud.get()),
                bytesize=int(self.var_databits.get()),
                stopbits=stopbits_map[self.var_stopbits.get()],
                parity=parity_map[self.var_parity.get()],
                timeout=0.2,
            )
        except Exception as exc:
            messagebox.showerror("打开串口失败", str(exc))
            return
        self.stop_event.clear()
        self.reader = SerialReader(self.ser, self.rx_queue, self.stop_event)
        self.reader.start()
        self.btn_open.config(text="关闭串口")
        self.start_time = time.time()
        self.status.set(f"已连接 {port}，波特率 {self.var_baud.get()}")

    def close_serial(self):
        self.stop_event.set()
        try:
            if self.ser and self.ser.is_open:
                self.ser.close()
        except Exception:
            pass
        self.ser = None
        self.btn_open.config(text="打开串口")
        self.status.set("已关闭串口")

    def check_queue(self):
        while True:
            try:
                item = self.rx_queue.get_nowait()
            except queue.Empty:
                break
            if item[0] == "ERROR":
                self.status.set("串口读取错误：" + item[1])
                self.close_serial()
                continue
            timestamp, text = item
            self.append_receive(text)
            parsed = parse_sensor_line(text)
            if parsed:
                self.add_data(timestamp, parsed)
        self.root.after(50, self.check_queue)

    def append_receive(self, text):
        if self.var_recv_mode.get() == "HEX模式":
            shown = " ".join(f"{b:02X}" for b in text.encode("utf-8", errors="replace")) + " "
        else:
            shown = text
        self.recv_text.insert("end", shown)
        if self.var_autoscroll.get():
            self.recv_text.see("end")

    def add_data(self, timestamp, parsed):
        if self.start_time is None:
            self.start_time = timestamp
        x = timestamp - self.start_time
        self.x_data.append(x)
        for key in FIELDS:
            old = self.data[key][-1] if self.data[key] else 0.0
            self.data[key].append(float(parsed.get(key, old)))
        self.sample_count += 1
        self.latest_vars["TEMP"].set(f"{self.data['TEMP'][-1]:.2f} ℃")
        self.latest_vars["HUM"].set(f"{self.data['HUM'][-1]:.2f} %")
        self.latest_vars["PITCH"].set(f"{self.data['PITCH'][-1]:.2f} °")
        self.latest_vars["ROLL"].set(f"{self.data['ROLL'][-1]:.2f} °")
        self.latest_vars["YAW"].set(f"{self.data['YAW'][-1]:.2f} °")
        alarm = int(round(self.data["ALARM"][-1]))
        self.latest_vars["ALARM"].set("报警" if alarm else "正常")
        self.csv_rows.append({
            "datetime": datetime.now().strftime("%Y-%m-%d %H:%M:%S.%f")[:-3],
            "time_s": f"{x:.3f}",
            "temp": f"{self.data['TEMP'][-1]:.3f}",
            "hum": f"{self.data['HUM'][-1]:.3f}",
            "pitch": f"{self.data['PITCH'][-1]:.3f}",
            "roll": f"{self.data['ROLL'][-1]:.3f}",
            "yaw": f"{self.data['YAW'][-1]:.3f}",
            "alarm": alarm,
        })
        self.status.set(f"已接收 {self.sample_count} 帧")

    def update_plot(self):
        if self.x_data:
            x = list(self.x_data)
            for key in ["TEMP", "HUM", "PITCH", "ROLL", "YAW"]:
                visible = self.plot_vars[key].get()
                self.lines[key].set_visible(visible)
                if visible:
                    self.lines[key].set_data(x, list(self.data[key]))
            self.ax.relim()
            self.ax.autoscale_view()
            self.ax.grid(True)
            self.canvas.draw_idle()
        self.root.after(200, self.update_plot)

    def send_data(self):
        if not self.ser or not self.ser.is_open:
            messagebox.showwarning("提示", "请先打开串口")
            return
        content = self.send_text.get("1.0", "end").strip()
        if not content:
            return
        try:
            if self.var_send_mode.get() == "HEX模式":
                data = bytes.fromhex(content.replace("\n", " ").replace("\r", " "))
            else:
                enc = "gbk" if self.var_encoding.get() == "GBK" else "utf-8"
                data = (content + "\r\n").encode(enc, errors="replace")
            self.ser.write(data)
            self.status.set(f"已发送 {len(data)} 字节")
        except Exception as exc:
            messagebox.showerror("发送失败", str(exc))

    def apply_points(self):
        try:
            n = int(self.var_points.get())
            if n < 10:
                return
        except Exception:
            return
        self.max_points = n
        old_x = list(self.x_data)[-n:]
        old_data = {k: list(self.data[k])[-n:] for k in FIELDS}
        self.x_data = deque(old_x, maxlen=n)
        self.data = {k: deque(old_data[k], maxlen=n) for k in FIELDS}
        self.status.set(f"显示点数已设置为 {n}")

    def clear_plot(self):
        self.x_data.clear()
        for key in FIELDS:
            self.data[key].clear()
        self.csv_rows.clear()
        self.sample_count = 0
        self.start_time = time.time()
        for key in ["TEMP", "HUM", "PITCH", "ROLL", "YAW"]:
            self.lines[key].set_data([], [])
        self.canvas.draw_idle()
        self.status.set("已清空波形和缓存数据")

    def save_csv(self):
        if not self.csv_rows:
            messagebox.showinfo("提示", "还没有可保存的数据")
            return
        filename = filedialog.asksaveasfilename(
            title="保存 CSV",
            defaultextension=".csv",
            filetypes=[("CSV 文件", "*.csv"), ("所有文件", "*.*")],
            initialfile=f"sensor_data_{datetime.now().strftime('%Y%m%d_%H%M%S')}.csv",
        )
        if not filename:
            return
        try:
            with open(filename, "w", newline="", encoding="utf-8-sig") as f:
                writer = csv.DictWriter(f, fieldnames=["datetime", "time_s", "temp", "hum", "pitch", "roll", "yaw", "alarm"])
                writer.writeheader()
                writer.writerows(self.csv_rows)
            messagebox.showinfo("保存成功", "已保存到：\n" + filename)
        except Exception as exc:
            messagebox.showerror("保存失败", str(exc))

    def inject_test_data(self):
        now = time.time()
        if self.start_time is None:
            self.start_time = now
        t = now - self.start_time
        line = (
            f"TEMP={25 + 2 * math.sin(t / 5):.2f},"
            f"HUM={55 + 5 * math.sin(t / 7):.2f},"
            f"PITCH={10 * math.sin(t / 3):.2f},"
            f"ROLL={8 * math.cos(t / 4):.2f},"
            f"YAW={90 + 20 * math.sin(t / 10):.2f},"
            f"ALARM={1 if int(t) % 20 > 15 else 0}\r\n"
        )
        self.append_receive(line)
        parsed = parse_sensor_line(line)
        self.add_data(now, parsed)

    def on_close(self):
        self.close_serial()
        self.root.destroy()


def main():
    root = tk.Tk()
    app = App(root)
    root.protocol("WM_DELETE_WINDOW", app.on_close)
    root.mainloop()


if __name__ == "__main__":
    main()
