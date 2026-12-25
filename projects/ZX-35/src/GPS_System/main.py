#!/usr/bin/env python3
# -*- coding: utf-8 -*-

"""
GPS定位系统主程序
Zexin MCU OpenSource
"""

import sys
import os
import subprocess

def setup_environment():
    """检查并安装必要的依赖"""
    try:
        import PyQt5
    except ImportError:
        print("正在安装PyQt5...")
        subprocess.check_call([sys.executable, "-m", "pip", "install", "PyQt5"])
    
    try:
        import serial
    except ImportError:
        print("正在安装pyserial...")
        subprocess.check_call([sys.executable, "-m", "pip", "install", "pyserial"])

def main():
    """主函数"""
    print("GPS定位系统启动中...")
    
    # 检查必要模块是否存在
    if not os.path.exists("gps_parser.py"):
        print("错误: 缺少gps_parser.py文件")
        return
    
    if not os.path.exists("gps_gui.py"):
        print("错误: 缺少gps_gui.py文件")
        return
    
    # 导入并运行GUI应用
    try:
        from gps_gui import main as gui_main
        gui_main()
    except Exception as e:
        print(f"启动GUI时出错: {e}")
        import traceback
        traceback.print_exc()

if __name__ == '__main__':
    # 设置环境
    setup_environment()
    main()