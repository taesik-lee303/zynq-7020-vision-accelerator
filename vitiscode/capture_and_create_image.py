#!/usr/bin/env python3
"""
UART 출력을 직접 캡처하여 이미지 생성 스크립트

사용법:
1. 시리얼 포트 연결 (COM 포트 또는 /dev/ttyUSB0 등)
2. Vitis 실행
3. 이 스크립트로 출력 캡처 및 이미지 생성

예시:
    python capture_and_create_image.py COM5 output_image.png
    python capture_and_create_image.py /dev/ttyUSB0 output_image.png
"""

import sys
import serial
import re
import numpy as np
from PIL import Image
import time

# 이미지 크기 설정
IMG_W = 320
IMG_H = 240
TOTAL_PIXELS = IMG_W * IMG_H

def capture_uart_output(port, baudrate=115200, timeout=30):
    """
    UART에서 출력 캡처
    
    Args:
        port: 시리얼 포트 (예: 'COM5', '/dev/ttyUSB0')
        baudrate: 보드레이트 (기본값: 115200)
        timeout: 타임아웃 (초)
    """
    try:
        ser = serial.Serial(port, baudrate, timeout=timeout)
        print(f"Connected to {port} at {baudrate} baud")
        print("Waiting for pixel data...")
        print("(Looking for 'Motion Compensated Frame' section...)")
        
        buffer = ""
        in_pixel_section = False
        pixel_lines = []
        
        while True:
            line = ser.readline().decode('utf-8', errors='ignore')
            if not line:
                continue
            
            print(line.rstrip())  # 실시간 출력 표시
            
            # "Motion Compensated Frame" 섹션 시작 감지
            if "Motion Compensated Frame" in line or "Full Frame" in line:
                in_pixel_section = True
                pixel_lines = []
                continue
            
            # 섹션 종료 감지
            if in_pixel_section and ("====" in line or "End of" in line):
                if "End of" in line:
                    break
            
            # 픽셀 데이터 수집
            if in_pixel_section:
                pixel_lines.append(line)
        
        ser.close()
        
        # 수집된 데이터 합치기
        pixel_data = "".join(pixel_lines)
        return pixel_data
        
    except serial.SerialException as e:
        print(f"Error opening serial port: {e}")
        print("\nAvailable ports:")
        import serial.tools.list_ports
        ports = serial.tools.list_ports.comports()
        for p in ports:
            print(f"  {p.device}")
        sys.exit(1)
    except KeyboardInterrupt:
        print("\nInterrupted by user")
        sys.exit(1)

def parse_pixel_data_from_text(text_content):
    """텍스트에서 픽셀 데이터 파싱"""
    # 모든 숫자 추출 (0-255 범위)
    numbers = re.findall(r'\b(\d{1,3})\b', text_content)
    
    pixels = []
    for num_str in numbers:
        pixel_value = int(num_str)
        if 0 <= pixel_value <= 255:
            pixels.append(pixel_value)
    
    return pixels

def create_image_from_pixels(pixels, output_path, img_width=IMG_W, img_height=IMG_H):
    """픽셀 배열로부터 이미지 생성"""
    expected_pixels = img_width * img_height
    actual_pixels = len(pixels)
    
    if actual_pixels < expected_pixels:
        print(f"Warning: Expected {expected_pixels} pixels, got {actual_pixels}")
        pixels.extend([0] * (expected_pixels - actual_pixels))
    elif actual_pixels > expected_pixels:
        print(f"Warning: Truncating from {actual_pixels} to {expected_pixels} pixels")
        pixels = pixels[:expected_pixels]
    
    # NumPy 배열로 변환 및 reshape
    pixel_array = np.array(pixels, dtype=np.uint8)
    image_data = pixel_array.reshape(img_height, img_width)
    
    # PIL Image 생성 (Grayscale)
    image = Image.fromarray(image_data, mode='L')
    image.save(output_path)
    
    print(f"\nImage saved to: {output_path}")
    print(f"Image size: {img_width} x {img_height}")
    
    return image

def main():
    """메인 함수"""
    if len(sys.argv) < 2:
        print("Usage:")
        print("  python capture_and_create_image.py <serial_port> [output_image]")
        print("")
        print("Examples:")
        print("  python capture_and_create_image.py COM5 output.png")
        print("  python capture_and_create_image.py /dev/ttyUSB0 output.png")
        sys.exit(1)
    
    port = sys.argv[1]
    output_path = sys.argv[2] if len(sys.argv) >= 3 else 'captured_image.png'
    
    # UART에서 데이터 캡처
    pixel_data = capture_uart_output(port)
    
    # 픽셀 데이터 파싱
    print("\nParsing pixel data...")
    pixels = parse_pixel_data_from_text(pixel_data)
    print(f"Found {len(pixels)} pixel values")
    
    # 이미지 생성
    create_image_from_pixels(pixels, output_path)
    print("Done!")

if __name__ == '__main__':
    main()

