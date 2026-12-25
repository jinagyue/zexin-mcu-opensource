import sys
import random
import os
from PyQt5.QtWidgets import (QApplication, QMainWindow, QWidget, QVBoxLayout, QHBoxLayout, 
                             QLabel, QPushButton, QTextEdit, QFrame, QGridLayout, QComboBox, 
                             QGroupBox, QFileDialog, QListWidget, QListWidgetItem)
from PyQt5.QtCore import QTimer, Qt, QThread, pyqtSignal
from PyQt5.QtGui import QFont, QColor, QPalette
from gps_parser import GPSData, parse_full_nmea, format_gps_data, SerialGPSReceiver, get_available_ports, GPSDataManager


class GPSWidget(QFrame):
    """
    自定义GPS数据显示控件
    """
    def __init__(self, title, parent=None):
        super().__init__(parent)
        self.setFrameStyle(QFrame.StyledPanel | QFrame.Raised)
        self.setLineWidth(2)
        layout = QVBoxLayout()
        
        self.title_label = QLabel(title)
        self.title_label.setAlignment(Qt.AlignCenter)
        self.title_label.setStyleSheet("font-weight: bold; font-size: 14px; color: #2c3e50;")
        layout.addWidget(self.title_label)
        
        self.value_label = QLabel("N/A")
        self.value_label.setAlignment(Qt.AlignCenter)
        self.value_label.setStyleSheet("font-size: 16px; color: #3498db; font-weight: bold;")
        layout.addWidget(self.value_label)
        
        self.setLayout(layout)
        
    def update_value(self, value):
        self.value_label.setText(str(value))


class HistoryPlayer(QThread):
    """
    历史数据播放线程
    """
    data_updated = pyqtSignal(object)
    
    def __init__(self, data_list, parent=None):
        super().__init__(parent)
        self.data_list = data_list
        self.is_playing = False
        self.play_speed = 1000  # 播放间隔（毫秒）
        
    def run(self):
        self.is_playing = True
        for item in self.data_list:
            if not self.is_playing:
                break
                
            try:
                gps_dict = item.get("gps_data", {})
                gps_data = GPSData.from_dict(gps_dict)
                # 使用信号确保在主线程中更新UI
                self.data_updated.emit(gps_data)
            except Exception as e:
                print(f"播放历史数据时出错: {e}")
                continue
            
            # 等待下一帧
            self.msleep(self.play_speed)
            
    def stop(self):
        self.is_playing = False


class GPSMainWindow(QMainWindow):
    """
    主窗口类
    """
    def __init__(self):
        super().__init__()
        self.gps_data = GPSData()
        self.serial_receiver = None
        self.history_player = None
        self.data_manager = GPSDataManager()
        self.continuous_save_enabled = False
        self.continuous_save_filename = None
        self.init_ui()
        self.setup_timer()
        
    def init_ui(self):
        self.setWindowTitle('GPS定位系统')
        self.setGeometry(100, 100, 1000, 700)
        self.setStyleSheet("""
            QMainWindow {
                background-color: #ecf0f1;
            }
            QPushButton {
                background-color: #3498db;
                color: white;
                border: none;
                padding: 10px;
                font-size: 14px;
                font-weight: bold;
                border-radius: 5px;
                min-width: 100px;
            }
            QPushButton:hover {
                background-color: #2980b9;
            }
            QPushButton:disabled {
                background-color: #bdc3c7;
            }
            QPushButton:checked {
                background-color: #e74c3c;
            }
            QTextEdit {
                background-color: #ffffff;
                border: 1px solid #bdc3c7;
                border-radius: 5px;
                font-family: Consolas, monospace;
            }
            QLabel {
                color: #2c3e50;
            }
            QComboBox {
                padding: 5px;
                border: 1px solid #bdc3c7;
                border-radius: 5px;
                background-color: white;
            }
            QGroupBox {
                font-weight: bold;
                border: 2px solid #bdc3c7;
                border-radius: 5px;
                margin-top: 10px;
                padding-top: 10px;
            }
            QGroupBox::title {
                subcontrol-origin: margin;
                subcontrol-position: top center;
                padding: 0 5px;
            }
            QListWidget {
                background-color: #ffffff;
                border: 1px solid #bdc3c7;
                border-radius: 5px;
            }
        """)
        
        # 创建中央部件
        central_widget = QWidget()
        self.setCentralWidget(central_widget)
        main_layout = QVBoxLayout(central_widget)
        
        # 标题
        title_label = QLabel('GPS定位系统')
        title_label.setAlignment(Qt.AlignCenter)
        title_label.setStyleSheet("font-size: 24px; font-weight: bold; color: #2c3e50; margin: 10px;")
        main_layout.addWidget(title_label)
        
        # 状态指示器 - 分别显示串口状态和GPS信号状态
        status_layout = QHBoxLayout()
        status_layout.addStretch()
        
        # 串口状态指示器
        self.serial_indicator = QLabel()
        self.serial_indicator.setFixedSize(20, 20)
        self.serial_indicator.setStyleSheet("background-color: red; border-radius: 10px;")
        self.serial_label = QLabel('串口未连接')
        self.serial_label.setStyleSheet("color: #e74c3c; font-weight: bold;")
        
        status_layout.addWidget(QLabel('串口状态:'))
        status_layout.addWidget(self.serial_indicator)
        status_layout.addWidget(self.serial_label)
        
        status_layout.addSpacing(20)
        
        # GPS信号状态指示器
        self.gps_signal_indicator = QLabel()
        self.gps_signal_indicator.setFixedSize(20, 20)
        self.gps_signal_indicator.setStyleSheet("background-color: red; border-radius: 10px;")
        self.gps_signal_label = QLabel('无GPS信号')
        self.gps_signal_label.setStyleSheet("color: #e74c3c; font-weight: bold;")
        
        status_layout.addWidget(QLabel('GPS信号:'))
        status_layout.addWidget(self.gps_signal_indicator)
        status_layout.addWidget(self.gps_signal_label)
        
        status_layout.addStretch()
        main_layout.addLayout(status_layout)
        
        # 串口控制区域
        serial_group = QGroupBox("串口控制")
        serial_layout = QHBoxLayout()
        
        self.port_combo = QComboBox()
        self.refresh_ports()
        
        self.baudrate_combo = QComboBox()
        self.baudrate_combo.addItems(['9600', '19200', '38400', '57600', '115200'])
        self.baudrate_combo.setCurrentText('9600')
        
        self.connect_button = QPushButton('连接串口')
        self.disconnect_button = QPushButton('断开串口')
        self.disconnect_button.setEnabled(False)
        self.refresh_button = QPushButton('刷新端口')
        
        self.connect_button.clicked.connect(self.connect_serial)
        self.disconnect_button.clicked.connect(self.disconnect_serial)
        self.refresh_button.clicked.connect(self.refresh_ports)
        
        serial_layout.addWidget(QLabel('串口:'))
        serial_layout.addWidget(self.port_combo)
        serial_layout.addWidget(QLabel('波特率:'))
        serial_layout.addWidget(self.baudrate_combo)
        serial_layout.addWidget(self.connect_button)
        serial_layout.addWidget(self.disconnect_button)
        serial_layout.addWidget(self.refresh_button)
        serial_layout.addStretch()
        
        serial_group.setLayout(serial_layout)
        main_layout.addWidget(serial_group)
        
        # 数据存储控制区域
        storage_group = QGroupBox("数据存储")
        storage_layout = QHBoxLayout()
        
        self.save_data_button = QPushButton('保存当前数据')
        self.save_continuous_button = QPushButton('连续保存')
        self.save_continuous_button.setCheckable(True)
        self.save_continuous_button.setChecked(False)
        self.save_continuous_button.toggled.connect(self.toggle_continuous_save)
        
        self.view_saved_button = QPushButton('查看已保存数据')
        
        self.save_data_button.clicked.connect(self.save_current_data)
        self.view_saved_button.clicked.connect(self.view_saved_data)
        
        storage_layout.addWidget(self.save_data_button)
        storage_layout.addWidget(self.save_continuous_button)
        storage_layout.addWidget(self.view_saved_button)
        storage_layout.addStretch()
        
        storage_group.setLayout(storage_layout)
        main_layout.addWidget(storage_group)
        
        # GPS数据展示区
        data_frame = QFrame()
        data_frame.setFrameStyle(QFrame.StyledPanel | QFrame.Raised)
        data_layout = QGridLayout(data_frame)
        data_layout.setSpacing(10)
        
        # 创建GPS数据控件
        self.lat_widget = GPSWidget('纬度 (Latitude)')
        self.lon_widget = GPSWidget('经度 (Longitude)')
        self.alt_widget = GPSWidget('海拔 (Altitude)')
        self.speed_widget = GPSWidget('速度 (Speed)')
        self.course_widget = GPSWidget('航向 (Course)')
        self.sat_widget = GPSWidget('卫星数 (Satellites)')
        self.date_widget = GPSWidget('日期 (Date)')
        self.time_widget = GPSWidget('时间 (Time)')
        
        # 添加控件到布局
        data_layout.addWidget(self.lat_widget, 0, 0)
        data_layout.addWidget(self.lon_widget, 0, 1)
        data_layout.addWidget(self.alt_widget, 0, 2)
        data_layout.addWidget(self.speed_widget, 1, 0)
        data_layout.addWidget(self.course_widget, 1, 1)
        data_layout.addWidget(self.sat_widget, 1, 2)
        data_layout.addWidget(self.date_widget, 2, 0)
        data_layout.addWidget(self.time_widget, 2, 1)
        
        main_layout.addWidget(data_frame)
        
        # 控制按钮
        button_layout = QHBoxLayout()
        self.start_button = QPushButton('开始接收')
        self.stop_button = QPushButton('停止接收')
        self.test_button = QPushButton('测试数据')
        
        self.start_button.clicked.connect(self.start_gps)
        self.stop_button.clicked.connect(self.stop_gps)
        self.test_button.clicked.connect(self.load_test_data)
        
        button_layout.addWidget(self.start_button)
        button_layout.addWidget(self.stop_button)
        button_layout.addWidget(self.test_button)
        button_layout.addStretch()
        main_layout.addLayout(button_layout)
        
        # 原始数据显示区域
        raw_data_label = QLabel('原始NMEA数据:')
        raw_data_label.setStyleSheet("font-weight: bold; font-size: 14px;")
        main_layout.addWidget(raw_data_label)
        
        self.raw_data_display = QTextEdit()
        self.raw_data_display.setMaximumHeight(100)
        self.raw_data_display.setReadOnly(True)
        main_layout.addWidget(self.raw_data_display)
        
        # 格式化数据显示区域
        formatted_label = QLabel('格式化数据:')
        formatted_label.setStyleSheet("font-weight: bold; font-size: 14px;")
        main_layout.addWidget(formatted_label)
        
        self.formatted_display = QTextEdit()
        self.formatted_display.setReadOnly(True)
        main_layout.addWidget(self.formatted_display)
        
        # 初始状态
        self.update_display()
        self.timer = None
        self.is_running = False
        
    def refresh_ports(self):
        """刷新可用串口列表"""
        self.port_combo.clear()
        ports = get_available_ports()
        self.port_combo.addItems(ports)
        
    def connect_serial(self):
        """连接串口"""
        port = self.port_combo.currentText()
        baudrate = int(self.baudrate_combo.currentText())
        
        if not port:
            self.gps_signal_label.setText('请选择串口')
            return
            
        try:
            self.serial_receiver = SerialGPSReceiver(port, baudrate)
            # 使用信号槽连接替代直接回调函数
            self.serial_receiver.data_received.connect(self.on_gps_data_received)
            
            # 设置连续保存状态
            if self.save_continuous_button.isChecked():
                self.serial_receiver.enable_save(True)
            
            if self.serial_receiver.connect():
                self.connect_button.setEnabled(False)
                self.disconnect_button.setEnabled(True)
                self.port_combo.setEnabled(False)
                self.baudrate_combo.setEnabled(False)
                self.serial_label.setText('串口已连接')
                self.serial_indicator.setStyleSheet("background-color: yellow; border-radius: 10px;")
            else:
                self.serial_label.setText('连接失败')
                self.serial_indicator.setStyleSheet("background-color: red; border-radius: 10px;")
        except Exception as e:
            self.serial_label.setText(f'连接错误: {str(e)}')
            self.serial_indicator.setStyleSheet("background-color: red; border-radius: 10px;")
            
    def disconnect_serial(self):
        """断开串口连接"""
        if self.serial_receiver:
            self.serial_receiver.disconnect()
            self.serial_receiver = None
            
        self.connect_button.setEnabled(True)
        self.disconnect_button.setEnabled(False)
        self.port_combo.setEnabled(True)
        self.baudrate_combo.setEnabled(True)
        self.serial_label.setText('串口已断开')
        self.serial_indicator.setStyleSheet("background-color: red; border-radius: 10px;")
        
    def toggle_continuous_save(self, checked):
        """切换连续保存状态"""
        self.continuous_save_enabled = checked
        if checked:
            # 生成新的文件名用于连续保存
            from datetime import datetime
            timestamp = datetime.now().strftime("%Y%m%d_%H%M%S")
            self.continuous_save_filename = f"gps_continuous_{timestamp}.json"
        else:
            self.continuous_save_filename = None
            
        # 如果使用串口，则也要控制串口的保存功能
        if self.serial_receiver:
            self.serial_receiver.enable_save(checked)
        
    def save_current_data(self):
        """保存当前数据"""
        if self.gps_data.valid:
            filename = self.data_manager.save_data(self.gps_data)
            if filename:
                self.statusBar().showMessage(f"数据已保存到: {filename}", 3000)
            else:
                self.statusBar().showMessage("保存数据失败", 3000)
        else:
            self.statusBar().showMessage("无有效数据可保存", 3000)
            
    def save_continuous_data(self):
        """保存连续数据"""
        if self.continuous_save_enabled and self.gps_data.valid:
            self.data_manager.save_data(self.gps_data, self.continuous_save_filename)
            
    def view_saved_data(self):
        """查看已保存数据"""
        # 创建历史数据查看对话框
        self.history_dialog = HistoryDialog(self.data_manager)
        self.history_dialog.data_selected.connect(self.play_history_data)
        self.history_dialog.show()
        
    def play_history_data(self, data_list):
        """播放历史数据"""
        # 停止当前的串口或模拟器
        if self.serial_receiver:
            self.serial_receiver.stop_receiving()
            
        if self.is_running:
            self.is_running = False
            self.simulation_timer.stop()
            
        # 创建并启动历史播放器
        self.history_player = HistoryPlayer(data_list)
        self.history_player.data_updated.connect(self.on_history_data_received)
        self.history_player.start()
        
        self.gps_signal_label.setText('历史数据播放中')
        self.gps_signal_indicator.setStyleSheet("background-color: purple; border-radius: 10px;")
        
    def on_history_data_received(self, gps_data):
        """处理历史数据"""
        self.gps_data = gps_data
        self.update_display()
        
    def on_gps_data_received(self, gps_data):
        """处理接收到的GPS数据"""
        # 使用信号槽机制确保UI更新在主线程中进行
        self.gps_data = gps_data
        self.update_display()
        
        # 连续保存数据（如果启用）
        self.save_continuous_data()
        
        # 在终端中输出数据有效性信息

        #print(f"GUI接收到数据: {'有效' if gps_data.valid else '无效'}")
        
    def setup_timer(self):
        # 设置定时器用于模拟数据更新
        self.simulation_timer = QTimer()
        self.simulation_timer.timeout.connect(self.simulate_data_update)
        
    def start_gps(self):
        """开始接收GPS数据"""
        if self.history_player and self.history_player.isRunning():
            self.history_player.stop()
            
        if self.serial_receiver:
            # 如果有串口连接，启动串口接收
            self.serial_receiver.start_receiving()
            self.serial_label.setText('串口接收中')
            self.serial_indicator.setStyleSheet("background-color: green; border-radius: 10px;")
        else:
            # 否则使用模拟数据
            self.is_running = True
            self.simulation_timer.start(1000)  # 每秒更新一次
            self.gps_signal_label.setText('模拟数据运行中')
            self.gps_signal_indicator.setStyleSheet("background-color: orange; border-radius: 10px;")
        
    def stop_gps(self):
        """停止接收GPS数据"""
        if self.history_player and self.history_player.isRunning():
            self.history_player.stop()
            self.gps_signal_label.setText('已停止历史播放')
            self.gps_signal_indicator.setStyleSheet("background-color: red; border-radius: 10px;")
            return
            
        if self.serial_receiver:
            # 停止串口接收
            self.serial_receiver.stop_receiving()
            self.serial_label.setText('串口已连接')
            self.serial_indicator.setStyleSheet("background-color: yellow; border-radius: 10px;")
        else:
            # 停止模拟数据
            self.is_running = False
            self.simulation_timer.stop()
            self.gps_signal_label.setText('已停止')
            self.gps_signal_indicator.setStyleSheet("background-color: red; border-radius: 10px;")
        
    def load_test_data(self):
        """加载测试数据"""
        # 停止历史播放
        if self.history_player and self.history_player.isRunning():
            self.history_player.stop()
            
        test_nmea = """$GNGGA,154124.000,3300.99262,N,11400.19035,E,1,06,5.0,17.9,M,-17.9,M,,*57
$GNRMC,154124.000,A,3300.99262,N,11400.19035,E,5.12,168.02,030425,,,A,V*0A"""
        
        self.raw_data_display.setText(test_nmea)
        parse_full_nmea(test_nmea, self.gps_data)
        self.update_display()
        
        # 如果启用了连续保存，也保存测试数据
        self.save_continuous_data()
        
    def simulate_data_update(self):
        """模拟数据更新"""
        # 生成一些随机的测试数据来模拟GPS更新
        lat = 33.0 + random.uniform(-0.01, 0.01)
        lon = 114.0 + random.uniform(-0.01, 0.01)
        alt = 17.9 + random.uniform(-2, 2)
        speed = 5.12 + random.uniform(-1, 1)
        course = 168.02 + random.uniform(-5, 5)
        satellites = random.randint(5, 8)
        
        # 更新GPS数据对象
        self.gps_data.valid = True
        self.gps_data.latitude = lat
        self.gps_data.longitude = lon
        self.gps_data.altitude = alt
        self.gps_data.speed = speed
        self.gps_data.course = course
        self.gps_data.satellites = satellites
        self.gps_data.date = "251127"
        self.gps_data.time = "154124.000"
        
        self.update_display()
        
        # 连续保存数据（如果启用）
        self.save_continuous_data()
        
    def update_display(self):
        """更新所有显示"""
        try:
            if self.gps_data.valid:
                self.lat_widget.update_value(f"{self.gps_data.latitude:.6f}°")
                self.lon_widget.update_value(f"{self.gps_data.longitude:.6f}°")
                self.alt_widget.update_value(f"{self.gps_data.altitude:.1f} m")
                self.speed_widget.update_value(f"{self.gps_data.speed:.2f} km/h")
                self.course_widget.update_value(f"{self.gps_data.course:.1f}°")
                self.sat_widget.update_value(self.gps_data.satellites)
                
                # 处理日期和时间显示
                if len(self.gps_data.date) >= 6:
                    year = int(self.gps_data.date[4:6]) + 2000
                    month = self.gps_data.date[2:4]
                    day = self.gps_data.date[0:2]
                    self.date_widget.update_value(f"{year}/{month}/{day}")
                else:
                    self.date_widget.update_value("N/A")
                    
                if len(self.gps_data.time) >= 6:
                    hour = (int(self.gps_data.time[0:2]) + 8) % 24  # 转换为北京时间
                    minute = self.gps_data.time[2:4]
                    second = self.gps_data.time[4:6]
                    self.time_widget.update_value(f"{hour:02d}:{minute}:{second}")
                else:
                    self.time_widget.update_value("N/A")
                    
                # 只在不是历史播放时更新状态
                if not (self.history_player and self.history_player.isRunning()):
                    self.gps_signal_label.setText('GPS信号有效')
                    self.gps_signal_indicator.setStyleSheet("background-color: green; border-radius: 10px;")
            else:
                self.lat_widget.update_value("N/A")
                self.lon_widget.update_value("N/A")
                self.alt_widget.update_value("N/A")
                self.speed_widget.update_value("N/A")
                self.course_widget.update_value("N/A")
                self.sat_widget.update_value("N/A")
                self.date_widget.update_value("N/A")
                self.time_widget.update_value("N/A")
                
                # 只在不是历史播放时更新状态
                if not (self.history_player and self.history_player.isRunning()) and not self.serial_receiver:
                    self.gps_signal_label.setText('无信号')
                    self.gps_signal_indicator.setStyleSheet("background-color: red; border-radius: 10px;")
                
            # 更新文本显示
            formatted_text = format_gps_data(self.gps_data)
            self.formatted_display.setText(formatted_text)
        except Exception as e:
            print(f"更新显示时出错: {e}")


class HistoryDialog(QMainWindow):
    """
    历史数据查看对话框
    """
    data_selected = pyqtSignal(list)
    
    def __init__(self, data_manager, parent=None):
        super().__init__(parent)
        self.data_manager = data_manager
        self.selected_file_data = None
        self.init_ui()
        self.load_file_list()
        
    def init_ui(self):
        self.setWindowTitle('历史数据查看')
        self.setGeometry(200, 200, 600, 400)
        
        central_widget = QWidget()
        self.setCentralWidget(central_widget)
        layout = QVBoxLayout(central_widget)
        
        # 文件列表
        file_label = QLabel('选择历史数据文件:')
        self.file_list = QListWidget()
        self.file_list.itemClicked.connect(self.load_file_data)
        
        # 数据预览
        preview_label = QLabel('数据预览:')
        self.preview_text = QTextEdit()
        self.preview_text.setReadOnly(True)
        
        # 按钮
        button_layout = QHBoxLayout()
        self.play_button = QPushButton('播放选中文件')
        self.play_button.clicked.connect(self.play_selected)
        self.play_button.setEnabled(False)
        close_button = QPushButton('关闭')
        close_button.clicked.connect(self.close)
        
        button_layout.addStretch()
        button_layout.addWidget(self.play_button)
        button_layout.addWidget(close_button)
        
        layout.addWidget(file_label)
        layout.addWidget(self.file_list)
        layout.addWidget(preview_label)
        layout.addWidget(self.preview_text)
        layout.addLayout(button_layout)
        
    def load_file_list(self):
        """加载文件列表"""
        files = self.data_manager.list_saved_files()
        self.file_list.clear()
        for file in files:
            item = QListWidgetItem(file)
            self.file_list.addItem(item)
            
    def load_file_data(self, item):
        """加载选中文件的数据"""
        filename = item.text()
        self.selected_file_data = self.data_manager.load_data(filename)
        
        if self.selected_file_data:
            # 显示预览信息
            preview = f"文件: {filename}\n"
            preview += f"记录数: {len(self.selected_file_data)}\n\n"
            
            if self.selected_file_data:
                first_record = self.selected_file_data[0]
                gps_data = first_record.get("gps_data", {})
                if gps_data.get("valid"):
                    preview += "首条记录:\n"
                    preview += f"  时间: {gps_data.get('time', 'N/A')}\n"
                    preview += f"  日期: {gps_data.get('date', 'N/A')}\n"
                    preview += f"  纬度: {gps_data.get('latitude', 'N/A')}\n"
                    preview += f"  经度: {gps_data.get('longitude', 'N/A')}\n"
                    preview += f"  速度: {gps_data.get('speed', 'N/A')} km/h\n"
                    
            self.preview_text.setText(preview)
            self.play_button.setEnabled(True)
        else:
            self.preview_text.setText("无法加载文件数据")
            self.play_button.setEnabled(False)
            
    def play_selected(self):
        """播放选中的数据"""
        if self.selected_file_data:
            self.data_selected.emit(self.selected_file_data)
            self.close()


def main():
    app = QApplication(sys.argv)
    window = GPSMainWindow()
    window.show()
    sys.exit(app.exec_())


if __name__ == '__main__':
    main()