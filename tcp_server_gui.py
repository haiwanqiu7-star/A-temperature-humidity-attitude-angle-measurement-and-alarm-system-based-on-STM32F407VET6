import socket
import threading
import tkinter as tk
from tkinter import scrolledtext
from datetime import datetime


SERVER_HOST = "0.0.0.0"   # 监听所有网卡
SERVER_PORT = 8080        # TCP端口，ESP32要连接这个端口


class TCPServerGUI:
    def __init__(self, root):
        self.root = root
        self.root.title("STM32 ESP32 TCP Server")

        self.server_socket = None
        self.client_socket = None
        self.running = False

        # 标题
        self.label = tk.Label(root, text="STM32 + ESP32 TCP Server", font=("Arial", 14))
        self.label.pack(pady=5)

        # 状态显示
        self.status_label = tk.Label(root, text="Status: Stopped", fg="red")
        self.status_label.pack(pady=5)

        # 接收数据显示框
        self.text_area = scrolledtext.ScrolledText(root, width=80, height=25)
        self.text_area.pack(padx=10, pady=10)

        # 按钮区域
        button_frame = tk.Frame(root)
        button_frame.pack(pady=5)

        self.start_button = tk.Button(button_frame, text="Start Server", width=15, command=self.start_server)
        self.start_button.grid(row=0, column=0, padx=5)

        self.stop_button = tk.Button(button_frame, text="Stop Server", width=15, command=self.stop_server)
        self.stop_button.grid(row=0, column=1, padx=5)

        self.clear_button = tk.Button(button_frame, text="Clear", width=15, command=self.clear_text)
        self.clear_button.grid(row=0, column=2, padx=5)

        # 关闭窗口时执行
        self.root.protocol("WM_DELETE_WINDOW", self.on_close)

    def log(self, message):
        """在窗口中打印日志"""
        now = datetime.now().strftime("%H:%M:%S")
        line = f"[{now}] {message}\n"
        self.text_area.insert(tk.END, line)
        self.text_area.see(tk.END)

        # 同时保存到电脑文件
        with open("tcp_log.txt", "a", encoding="utf-8") as f:
            f.write(line)

    def start_server(self):
        """启动TCP服务器"""
        if self.running:
            self.log("Server already running.")
            return

        self.running = True
        self.status_label.config(text=f"Status: Listening on port {SERVER_PORT}", fg="green")

        thread = threading.Thread(target=self.server_thread, daemon=True)
        thread.start()

        self.log(f"Server started. Listening on 0.0.0.0:{SERVER_PORT}")

    def server_thread(self):
        """TCP服务器线程"""
        try:
            self.server_socket = socket.socket(socket.AF_INET, socket.SOCK_STREAM)

            # 允许端口快速复用，避免刚关闭后不能马上重开
            self.server_socket.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)

            self.server_socket.bind((SERVER_HOST, SERVER_PORT))
            self.server_socket.listen(1)

            while self.running:
                self.log("Waiting for ESP32 connection...")

                try:
                    self.client_socket, client_addr = self.server_socket.accept()
                except OSError:
                    break

                self.log(f"ESP32 connected: {client_addr}")

                self.handle_client(self.client_socket)

        except Exception as e:
            self.log(f"Server error: {e}")
        finally:
            self.stop_server()

    def handle_client(self, client_socket):
        """处理ESP32发来的数据"""
        try:
            while self.running:
                data = client_socket.recv(1024)

                if not data:
                    self.log("Client disconnected.")
                    break

                try:
                    text = data.decode("utf-8", errors="ignore").strip()
                except Exception:
                    text = str(data)

                if text:
                    self.log(f"RX: {text}")

        except Exception as e:
            self.log(f"Client error: {e}")
        finally:
            try:
                client_socket.close()
            except Exception:
                pass

    def stop_server(self):
        """停止TCP服务器"""
        self.running = False
        self.status_label.config(text="Status: Stopped", fg="red")

        try:
            if self.client_socket:
                self.client_socket.close()
                self.client_socket = None
        except Exception:
            pass

        try:
            if self.server_socket:
                self.server_socket.close()
                self.server_socket = None
        except Exception:
            pass

    def clear_text(self):
        """清空显示区"""
        self.text_area.delete(1.0, tk.END)

    def on_close(self):
        """关闭窗口"""
        self.stop_server()
        self.root.destroy()


if __name__ == "__main__":
    root = tk.Tk()
    app = TCPServerGUI(root)
    root.mainloop()