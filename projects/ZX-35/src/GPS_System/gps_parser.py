import re
import math
from typing import List, Tuple
import serial
import threading
import json
import os
from datetime import datetime
from serial.tools import list_ports
from PyQt5.QtCore import QObject, pyqtSignal


class GPSData:
    """
    GPS数据结构体
    """

    def __init__(self):
        self.valid = False
        self.latitude = 0.0
        self.longitude = 0.0
        self.altitude = 0.0
        self.speed = 0.0
        self.date = ""
        self.time = ""
        self.course = 0.0
        self.satellites = 0

    def to_dict(self):
        """将GPS数据转换为字典格式"""
        return {
            "valid": self.valid,
            "latitude": self.latitude,
            "longitude": self.longitude,
            "altitude": self.altitude,
            "speed": self.speed,
            "date": self.date,
            "time": self.time,
            "course": self.course,
            "satellites": self.satellites
        }

    @classmethod
    def from_dict(cls, data_dict):
        """从字典创建GPSData实例"""
        gps = cls()
        gps.valid = data_dict.get("valid", False)
        gps.latitude = data_dict.get("latitude", 0.0)
        gps.longitude = data_dict.get("longitude", 0.0)
        gps.altitude = data_dict.get("altitude", 0.0)
        gps.speed = data_dict.get("speed", 0.0)
        gps.date = data_dict.get("date", "")
        gps.time = data_dict.get("time", "")
        gps.course = data_dict.get("course", 0.0)
        gps.satellites = data_dict.get("satellites", 0)
        return gps


def nmea_to_decimal(nmea_coord: float) -> float:
    """
    度分格式转十进制
    参数：nmea_coord - 原始度分数值（DDMM.MMMMM格式）
    返回：十进制坐标（float）
    """
    # 提取度数部分
    degrees = int(nmea_coord / 100)

    # 提取分钟部分
    minutes = nmea_coord - degrees * 100

    # 转换公式：度 + 分/60
    return degrees + minutes / 60.0


def split_nmea_sentences(input_str: str) -> List[str]:
    """
    分割原始NMEA字符串为独立语句
    参数：
      input_str - 原始字符串（可能包含多个$开头语句）
    返回：分割后的语句列表
    """
    # 使用正则表达式查找所有以$开头的句子
    sentences = re.findall(r'\$[^$]*', input_str)
    return sentences


def parse_gngga(data: str, gps: GPSData) -> None:
    """
    解析GNGGA语句（主要定位信息）
    参数：
      data - 单条GGA语句（必须以$开头）
      gps - 要更新的数据结构对象
    """
    parts = data.split(',')

    if len(parts) > 9:
        try:
            # UTC时间（hhmmss.sss）
            if parts[1]:
                gps.time = parts[1]

            # 纬度（DDMM.MMMMM）
            if parts[2] and parts[3]:
                gps.latitude = nmea_to_decimal(float(parts[2]))
                # 纬度半球（N/S）
                if parts[3] == 'S':
                    gps.latitude *= -1

            # 经度（DDDMM.MMMMM）
            if parts[4] and parts[5]:
                gps.longitude = nmea_to_decimal(float(parts[4]))
                # 经度半球（E/W）
                if parts[5] == 'W':
                    gps.longitude *= -1

            # 定位状态（0=无效，1=GPS，2=差分）
            fix_status = int(parts[6]) if parts[6] else 0
            gps.valid = fix_status > 0

            # 使用卫星数量
            if parts[7]:
                gps.satellites = int(parts[7])

            # 海拔高度（可能有负值）
            if parts[9]:
                gps.altitude = float(parts[9])
        except ValueError:
            # 当解析数值出现异常时，将GPS标记为无效
            gps.valid = False


def parse_gnrmc(data: str, gps: GPSData) -> None:
    """
    解析GNRMC语句（推荐最小定位信息）
    参数：
      data - 单条RMC语句
      gps - 要更新的数据结构对象
    """
    parts = data.split(',')
    
    if len(parts) > 9:
        try:
            # UTC时间（可能覆盖GGA时间）
            if parts[1]:
                gps.time = parts[1]

            # 状态指示（A=有效，V=无效）
            status = parts[2] if parts[2] else 'V'

            if status == 'A':
                # 纬度（DDMM.MMMMM）
                if parts[3] and parts[4]:
                    gps.latitude = nmea_to_decimal(float(parts[3]))
                    # 纬度半球
                    if parts[4] == 'S':
                        gps.latitude *= -1

                # 经度（DDDMM.MMMMM）
                if parts[5] and parts[6]:
                    gps.longitude = nmea_to_decimal(float(parts[5]))
                    # 经度半球
                    if parts[6] == 'W':
                        gps.longitude *= -1

                # 地面速度（节）
                # 将速度从节转换为km/h
                if parts[7]:
                    gps.speed = float(parts[7]) * 1.852

                # 地面航向
                if parts[8]:
                    gps.course = float(parts[8])

                # UTC日期（ddmmyy）
                if parts[9]:
                    gps.date = parts[9]
        except ValueError:
            # 当解析数值出现异常时，将GPS标记为无效
            gps.valid = False


def parse_full_nmea(nmea_str: str, gps: GPSData) -> None:
    """
    主解析函数（处理完整数据流）
    参数：
      nmea_str - 原始NMEA字符串（可能包含多条语句）
      gps - 要更新的数据结构对象
    """
    sentences = split_nmea_sentences(nmea_str)

    # 状态保持：GGA的有效性优先级高于RMC
    gga_valid = False
    original_valid = gps.valid  # 保存原始状态

    for sentence in sentences:
        try:
            if sentence.startswith('$GNGGA'):
                # 解析GNGGA语句
                parse_gngga(sentence, gps)
                # 记录最新GGA状态
                gga_valid = gps.valid

            elif sentence.startswith('$GNRMC'):
                # 解析GNRMC语句
                parse_gnrmc(sentence, gps)
                # 最终有效性需要GGA和RMC同时有效
                gps.valid = gga_valid and gps.valid
        except Exception as e:
            # 如果解析单个语句时出错，恢复原始有效性状态
            gps.valid = original_valid
            print(f"解析语句 '{sentence[:10]}...' 时出错: {e}")
            continue


def format_gps_data(gps: GPSData) -> str:
    """
    格式化输出GPS信息
    参数：gps - 要打印的数据结构对象
    """
    if not gps.valid:
        return "[Status] No valid GPS signal"

    try:
        year = int(gps.date[4:6]) + 2000 if len(gps.date) >= 6 else 0
        month = gps.date[2:4] if len(gps.date) >= 4 else "00"
        day = gps.date[0:2] if len(gps.date) >= 2 else "00"
        
        hour = (int(gps.time[0:2]) + 8) % 24 if len(gps.time) >= 2 else 0
        minute = gps.time[2:4] if len(gps.time) >= 4 else "00"
        second = gps.time[4:6] if len(gps.time) >= 6 else "00"
        
        result = f"""[Status] GPS signal valid
Latitude: {gps.latitude:.6f}
Longitude: {gps.longitude:.6f}
Altitude: {gps.altitude:.1f} meters
Speed: {gps.speed:.1f} km/h
Date: {year}/{month}/{day}
Time: {hour:02d}:{minute}:{second}
Course: {gps.course:.1f} degrees
Satellites in use: {gps.satellites}"""
        return result
    except Exception as e:
        return f"Error formatting GPS data: {str(e)}"


def get_available_ports() -> List[str]:
    """
    获取可用的串口列表
    返回：串口名称列表
    """
    ports = list_ports.comports()
    return [port.device for port in ports]


class GPSDataManager:
    """
    GPS数据管理器，负责数据存储和历史回放
    """
    
    def __init__(self, storage_dir="gps_data"):
        self.storage_dir = storage_dir
        # 创建存储目录
        if not os.path.exists(storage_dir):
            os.makedirs(storage_dir)
            
    def save_data(self, gps_data: GPSData, filename=None):
        """
        保存GPS数据到文件
        """
        if filename is None:
            # 使用时间戳生成文件名
            timestamp = datetime.now().strftime("%Y%m%d_%H%M%S")
            filename = f"gps_data_{timestamp}.json"
            
        filepath = os.path.join(self.storage_dir, filename)
        
        try:
            # 读取现有数据（如果文件存在）
            if os.path.exists(filepath):
                with open(filepath, 'r', encoding='utf-8') as f:
                    data_list = json.load(f)
            else:
                data_list = []
                
            # 添加新数据
            data_entry = {
                "timestamp": datetime.now().isoformat(),
                "gps_data": gps_data.to_dict()
            }
            data_list.append(data_entry)
            
            # 写入文件
            with open(filepath, 'w', encoding='utf-8') as f:
                json.dump(data_list, f, ensure_ascii=False, indent=2)
                
            return filepath
        except Exception as e:
            print(f"保存数据时出错: {e}")
            return None
            
    def load_data(self, filename):
        """
        从文件加载GPS数据
        """
        filepath = os.path.join(self.storage_dir, filename)
        try:
            with open(filepath, 'r', encoding='utf-8') as f:
                data_list = json.load(f)
            return data_list
        except Exception as e:
            print(f"加载数据时出错: {e}")
            return None
            
    def list_saved_files(self):
        """
        列出所有保存的数据文件
        """
        try:
            files = [f for f in os.listdir(self.storage_dir) if f.endswith('.json')]
            return files
        except Exception as e:
            print(f"列出文件时出错: {e}")
            return []


class SerialGPSReceiver(QObject):
    """
    串口GPS接收器类
    """
    # 定义信号，用于通知GUI更新
    data_received = pyqtSignal(object)
    
    def __init__(self, port: str, baudrate: int = 9600):
        super().__init__()
        self.port = port
        self.baudrate = baudrate
        self.serial_conn = None
        self.is_running = False
        self.thread = None
        self.gps_data = GPSData()
        self.data_callback = None
        self.data_manager = GPSDataManager()
        self.save_enabled = False
        self.current_filename = None
        
    def set_callback(self, callback):
        """
        设置数据回调函数
        """
        self.data_callback = callback
        # 连接信号到回调函数
        self.data_received.connect(callback)
        
    def enable_save(self, enabled=True):
        """
        启用或禁用数据保存
        """
        self.save_enabled = enabled
        if enabled and not self.current_filename:
            # 生成新的文件名用于连续保存
            timestamp = datetime.now().strftime("%Y%m%d_%H%M%S")
            self.current_filename = f"gps_continuous_{timestamp}.json"
        
    def connect(self) -> bool:
        """
        连接到串口
        """
        try:
            self.serial_conn = serial.Serial(self.port, self.baudrate, timeout=1)
            return True
        except Exception as e:
            print(f"连接串口失败: {e}")
            return False
            
    def disconnect(self):
        """
        断开串口连接
        """
        self.is_running = False
        if self.thread and self.thread.is_alive():
            self.thread.join()
        if self.serial_conn and self.serial_conn.is_open:
            self.serial_conn.close()
        # 重置文件名，为下次连续保存做准备
        self.current_filename = None
            
    def start_receiving(self):
        """
        开始接收数据
        """
        if not self.serial_conn or not self.serial_conn.is_open:
            if not self.connect():
                return
                
        self.is_running = True
        self.thread = threading.Thread(target=self._receive_data, daemon=True)
        self.thread.start()
        
    def stop_receiving(self):
        """
        停止接收数据
        """
        self.is_running = False
        if self.thread and self.thread.is_alive():
            self.thread.join()
        # 重置文件名，为下次连续保存做准备
        self.current_filename = None
            
    def _receive_data(self):
        """
        在独立线程中接收串口数据
        """
        buffer = ""
        while self.is_running:
            try:
                if self.serial_conn.in_waiting > 0:
                    data = self.serial_conn.read(self.serial_conn.in_waiting).decode('utf-8', errors='ignore')
                    buffer += data
                    
                    # 检查是否收到完整的NMEA语句
                    while '\n' in buffer:
                        line, buffer = buffer.split('\n', 1)
                        line = line.strip()
                        
                        # 处理NMEA语句
                        if line.startswith('$'):
                            # 解析GPS数据
                            parse_full_nmea(line, self.gps_data)
                            
                            # 保存数据（如果启用）
                            if self.save_enabled:
                                self.data_manager.save_data(self.gps_data, self.current_filename)
                            
                            # 在终端中输出串口数据和有效性信息
                            print(f"串口数据: {line}")
                            print(f"数据有效性: {'有效' if self.gps_data.valid else '无效'}")
                            
                            # 发送信号通知GUI更新
                            self.data_received.emit(self.gps_data)
                else:
                    # 短暂休眠以避免占用过多CPU
                    threading.Event().wait(0.1)
            except Exception as e:
                print(f"接收数据时出错: {e}")
                continue


def test_gps():
    """
    测试用例
    """
    # 初始化数据结构
    gps = GPSData()

    # 测试数据（模拟真实设备输出）
    valid_gga = """$GNGGA,154124.000,3300.99262,N,11400.19035,E,1,06,5.0,17.9,M,-17.9,M,,*57
$GNGLL,3300.99262,N,11400.19035,E,154124.000,A,A*4C
$GNGSA,A,3,10,23,24,,,,,,,,,,7.0,5.0,4.9,1*38
$GNGSA,A,3,21,42,43,,,,,,,,,,7.0,5.0,4.9,4*39
$GPGSV,2,1,07,05,05,124,,10,36,319,21,12,,,04,15,32,063,,0*5D
$GPGSV,2,2,07,23,75,014,11,24,62,054,14,32,,,18,0*6A
$BDGSV,2,1,05,13,,,14,21,62,011,19,22,,,06,42,31,304,22,0*7F
$BDGSV,2,2,05,43,16,294,22,0*4E
$GNRMC,154124.000,A,3300.99262,N,11400.19035,E,5.12,168.02,030425,,,A,V*0A
$GNVTG,168.02,T,,M,5.12,N,9.48,K,A*2D
$GNZDA,154124.000,03,04,2025,00,00*4D
$GPTXT,01,01,01,ANTENNA OK*35
$GNGGA,154125.000,3300.99111,N,11400.19066,E,1,05,5.2,17.9,M,-17.9,M,,*56
$GNGLL,3300.99111,N,11400.19066,E,154125.000,A,A*4C
$GNGSA,A,3,10,23,24,,,,,,,,,,7.3,5.2,5.2,1*33
$GNGSA,A,3,21,43,,,,,,,,,,,7.3,5.2,5.2,4*34
$GPGSV,2,1,07,05,05,124,,10,36,319,21,12,,,04,15,32,063,,0*5D
$GPGSV,2,2,07,23,75,014,11,24,62,054,14,32,,,18,0*6A
$BDGSV,2,1,05,13,,,14,21,62,011,19,22,,,06,42,31,304,07,0*78
$BDGSV,2,2,05,43,16,294,20,0*4C
$GNRMC,154125.000,A,3300.99111,N,11400.19066,E,5.26,169.24,030425,,,A,V*08
$GNVTG,169.24,T,,M,5.26,N,9.73,K,A*27
$GNZDA,154125.000,03,04,2025,00,00*4C
$GPTXT,01,01,01,ANTENNA OK*35"""

    # 执行解析并输出
    parse_full_nmea(valid_gga, gps)
    return gps


if __name__ == "__main__":
    gps_data = test_gps()
    print(format_gps_data(gps_data))