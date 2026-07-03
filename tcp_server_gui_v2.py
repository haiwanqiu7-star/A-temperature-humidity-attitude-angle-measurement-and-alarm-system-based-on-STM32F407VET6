import socket
import threading
import tkinter as tk
from tkinter import scrolledtext
from datetime import datetime
import queue
import csv
import os


SERVER_HOST = "0.0.0.0"
SERVER_PORT = 8080

LOG_FILE = "tcp_log.txt"
CSV_FILE = "tcp_data.csv"


class TCPServerGUI:
    def __init__(self, root):
        self.root = root
        self.root.title("STM32 + ESP32 TCP Server V2")

        self.server_socket = None
        self.client_socket = None
        self.client_addr = None
        self.running = False

        self.client_lock = threading.Lock()
        self.ui_queue = queue.Queue()

        self.rx_buffer = ""

        self.build_ui()
        self.init_csv()

        self.root.protocol("WM_DELETE_WINDOW", self.on_close)
        self.root.after(100, self.process_ui_queue)

    def build_ui(self):
        title = tk.Label(self.root, text="STM32 + ESP32 双向 TCP 上位机", font=("Arial", 15, "bold"))
        title.pack(pady=6)

        self.status_label = tk.Label(self.root, text="Status: Stopped", fg="red", font=("Arial", 11))
        self.status_label.pack(pady=3)

        info_label = tk.Label(
            self.root,
            text=f"Server: 0.0.0.0:{SERVER_PORT}    ESP32 连接时填写电脑真实 IPv4 地址 + 端口 {SERVER_PORT}",
            fg="blue"
        )
        info_label.pack(pady=3)

        data_frame = tk.LabelFrame(self.root, text="实时数据解析")
        data_frame.pack(fill=tk.X, padx=10, pady=6)

        self.value_labels = {}

        items = [
            ("TEMP", "温度"),
            ("HUM", "湿度"),
            ("PRESS", "气压"),
            ("PITCH", "Pitch"),
            ("ROLL", "Roll"),
            ("YAW", "Yaw"),
            ("ALARM", "报警状态"),
        ]

        for i, (key, name) in enumerate(items):
            tk.Label(data_frame, text=f"{name}:").grid(row=i // 4, column=(i % 4) * 2, padx=6, pady=5, sticky="e")
            label = tk.Label(data_frame, text="--", width=14, anchor="w", fg="darkgreen")
            label.grid(row=i // 4, column=(i % 4) * 2 + 1, padx=6, pady=5, sticky="w")
            self.value_labels[key] = label

        log_frame = tk.LabelFrame(self.root, text="收发日志")
        log_frame.pack(fill=tk.BOTH, expand=True, padx=10, pady=6)

        self.text_area = scrolledtext.ScrolledText(log_frame, width=90, height=23)
        self.text_area.pack(fill=tk.BOTH, expand=True, padx=6, pady=6)

        cmd_frame = tk.LabelFrame(self.root, text="发送命令给 STM32")
        cmd_frame.pack(fill=tk.X, padx=10, pady=6)

        self.cmd_entry = tk.Entry(cmd_frame, width=60)
        self.cmd_entry.grid(row=0, column=0, padx=6, pady=6, sticky="we")
        self.cmd_entry.bind("<Return>", lambda event: self.send_command())

        send_button = tk.Button(cmd_frame, text="发送命令", width=12, command=self.send_command)
        send_button.grid(row=0, column=1, padx=6, pady=6)

        cmd_frame.columnconfigure(0, weight=1)

        quick_frame = tk.Frame(self.root)
        quick_frame.pack(fill=tk.X, padx=10, pady=3)

        quick_cmds = [
            "MODE=ECO",
            "MODE=NORMAL",
            "SET_TEMP=30.0",
            "LOG=ON",
            "LOG=OFF",
            "BUZZER=OFF",
            "UPLOAD=ONCE",
        ]

        for i, cmd in enumerate(quick_cmds):
            btn = tk.Button(quick_frame, text=cmd, command=lambda c=cmd: self.quick_send(c))
            btn.grid(row=0, column=i, padx=3, pady=3)

        button_frame = tk.Frame(self.root)
        button_frame.pack(pady=6)

        self.start_button = tk.Button(button_frame, text="Start Server", width=15, command=self.start_server)
        self.start_button.grid(row=0, column=0, padx=5)

        self.stop_button = tk.Button(button_frame, text="Stop Server", width=15, command=self.stop_server)
        self.stop_button.grid(row=0, column=1, padx=5)

        self.clear_button = tk.Button(button_frame, text="Clear", width=15, command=self.clear_text)
        self.clear_button.grid(row=0, column=2, padx=5)

    def init_csv(self):
        if not os.path.exists(CSV_FILE):
            with open(CSV_FILE, "w", newline="", encoding="utf-8") as f:
                writer = csv.writer(f)
                writer.writerow([
                    "time",
                    "raw",
                    "TEMP",
                    "HUM",
                    "PRESS",
                    "PITCH",
                    "ROLL",
                    "YAW",
                    "ALARM"
                ])

    def ui_log(self, message):
        self.ui_queue.put(("log", message))

    def ui_status(self, message, color):
        self.ui_queue.put(("status", message, color))

    def ui_values(self, values):
        self.ui_queue.put(("values", values))

    def process_ui_queue(self):
        try:
            while True:
                item = self.ui_queue.get_nowait()

                if item[0] == "log":
                    self.write_log_to_gui(item[1])

                elif item[0] == "status":
                    _, text, color = item
                    self.status_label.config(text=text, fg=color)

                elif item[0] == "values":
                    _, values = item
                    for key, value in values.items():
                        if key in self.value_labels:
                            self.value_labels[key].config(text=str(value))

        except queue.Empty:
            pass

        self.root.after(100, self.process_ui_queue)

    def write_log_to_gui(self, message):
        now = datetime.now().strftime("%H:%M:%S")
        line = f"[{now}] {message}\n"

        self.text_area.insert(tk.END, line)
        self.text_area.see(tk.END)

        with open(LOG_FILE, "a", encoding="utf-8") as f:
            f.write(line)

    def start_server(self):
        if self.running:
            self.ui_log("Server already running.")
            return

        self.running = True
        self.ui_status(f"Status: Listening on port {SERVER_PORT}", "green")

        thread = threading.Thread(target=self.server_thread, daemon=True)
        thread.start()

        self.ui_log(f"Server started. Listening on 0.0.0.0:{SERVER_PORT}")

    def server_thread(self):
        try:
            self.server_socket = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
            self.server_socket.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
            self.server_socket.bind((SERVER_HOST, SERVER_PORT))
            self.server_socket.listen(1)

            while self.running:
                self.ui_log("Waiting for ESP32 connection...")

                try:
                    client, addr = self.server_socket.accept()
                except OSError:
                    break

                with self.client_lock:
                    if self.client_socket:
                        try:
                            self.client_socket.close()
                        except Exception:
                            pass

                    self.client_socket = client
                    self.client_addr = addr

                self.ui_status(f"Status: ESP32 Connected {addr}", "green")
                self.ui_log(f"ESP32 connected: {addr}")

                self.handle_client(client)

        except Exception as e:
            self.ui_log(f"Server error: {e}")
        finally:
            self.running = False
            self.ui_status("Status: Stopped", "red")

    def handle_client(self, client):
        try:
            client.settimeout(1.0)

            while self.running:
                try:
                    data = client.recv(1024)
                except socket.timeout:
                    continue
                except OSError:
                    break

                if not data:
                    self.ui_log("Client disconnected.")
                    break

                text = data.decode("utf-8", errors="ignore")
                self.process_received_text(text)

        except Exception as e:
            self.ui_log(f"Client error: {e}")

        finally:
            try:
                client.close()
            except Exception:
                pass

            with self.client_lock:
                if self.client_socket is client:
                    self.client_socket = None
                    self.client_addr = None

            self.ui_status("Status: Client disconnected, waiting...", "orange")

    def process_received_text(self, text):
        self.rx_buffer += text

        while "\n" in self.rx_buffer:
            line, self.rx_buffer = self.rx_buffer.split("\n", 1)
            line = line.strip("\r").strip()

            if line:
                self.handle_rx_line(line)

    def handle_rx_line(self, line):
        self.ui_log(f"RX: {line}")

        values = self.parse_sensor_line(line)

        if values:
            self.ui_values(values)
            self.save_csv(line, values)

    def parse_sensor_line(self, line):
        """
        推荐 STM32 发送格式：
        TEMP=25.78,HUM=54.45,PRESS=1007.28,PITCH=3.33,ROLL=-0.62,YAW=22.70,ALARM=0
        """
        result = {}

        parts = line.split(",")

        for part in parts:
            part = part.strip()

            if "=" not in part:
                continue

            key, value = part.split("=", 1)
            key = key.strip().upper()
            value = value.strip()

            if key in ["TEMP", "HUM", "PRESS", "PITCH", "ROLL", "YAW", "ALARM"]:
                result[key] = value

        return result

    def save_csv(self, raw_line, values):
        now = datetime.now().strftime("%Y-%m-%d %H:%M:%S")

        row = [
            now,
            raw_line,
            values.get("TEMP", ""),
            values.get("HUM", ""),
            values.get("PRESS", ""),
            values.get("PITCH", ""),
            values.get("ROLL", ""),
            values.get("YAW", ""),
            values.get("ALARM", ""),
        ]

        try:
            with open(CSV_FILE, "a", newline="", encoding="utf-8") as f:
                writer = csv.writer(f)
                writer.writerow(row)
        except Exception as e:
            self.ui_log(f"CSV save error: {e}")

    def send_command(self):
        cmd = self.cmd_entry.get().strip()

        if not cmd:
            self.ui_log("TX failed: empty command.")
            return

        self.send_to_client(cmd)

    def quick_send(self, cmd):
        self.cmd_entry.delete(0, tk.END)
        self.cmd_entry.insert(0, cmd)
        self.send_to_client(cmd)

    def send_to_client(self, cmd):
        with self.client_lock:
            client = self.client_socket

        if client is None:
            self.ui_log(f"TX failed, no ESP32 connected: {cmd}")
            return

        try:
            # 结尾加 \n，方便 ESP32 readStringUntil('\n') 读取一整条命令
            data = (cmd + "\n").encode("utf-8")
            client.sendall(data)
            self.ui_log(f"TX: {cmd}")
        except Exception as e:
            self.ui_log(f"TX error: {e}")

            with self.client_lock:
                try:
                    if self.client_socket:
                        self.client_socket.close()
                except Exception:
                    pass

                self.client_socket = None
                self.client_addr = None

    def stop_server(self):
        self.running = False

        with self.client_lock:
            try:
                if self.client_socket:
                    self.client_socket.close()
            except Exception:
                pass

            self.client_socket = None
            self.client_addr = None

        try:
            if self.server_socket:
                self.server_socket.close()
        except Exception:
            pass

        self.server_socket = None
        self.ui_status("Status: Stopped", "red")
        self.ui_log("Server stopped.")

    def clear_text(self):
        self.text_area.delete(1.0, tk.END)

    def on_close(self):
        self.stop_server()
        self.root.destroy()


if __name__ == "__main__":
    root = tk.Tk()
    app = TCPServerGUI(root)
    root.mainloop()