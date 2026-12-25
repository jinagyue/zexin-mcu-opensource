import sys
import os
sys.path.append(os.path.dirname(os.path.abspath(__file__)))

from gps_parser import GPSData, parse_full_nmea

# 测试无效数据
invalid_nmea_data = "$GNGGA,,,,,,0,00,25.5,,,,,,*64 $GNGLL,,,,,,V,M*79 $GNGSA,A,1,,,,,,,,,,,,,25.5,25.5,25.5,1*01 $GNGSA,A,1,,,,,,,,,,,,,25.5,25.5,25.5,4*04 $GPGSV,1,1,00,0*65 $BDGSV,1,1,00,0*74 $GNRMC,,V,,,,,,,,,,M,V*34 $GNVTG,,,,,,,,,M*2D $GNZDA,,,,,,*56 $GPTXT,01,01,01,ANTENNA OK*35"

def test_parse_invalid_data():
    gps = GPSData()
    try:
        parse_full_nmea(invalid_nmea_data, gps)
        print("解析完成，GPS数据状态:", gps.valid)
        if gps.valid:
            print("纬度:", gps.latitude)
            print("经度:", gps.longitude)
        else:
            print("GPS数据无效")
    except Exception as e:
        print("解析过程中出现异常:", str(e))
        import traceback
        traceback.print_exc()

if __name__ == "__main__":
    test_parse_invalid_data()