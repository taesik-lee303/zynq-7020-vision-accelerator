#!/usr/bin/env python3
"""
Motion Estimation 결과로부터 이미지 생성 스크립트

사용법:
1. Vitis에서 출력된 전체 픽셀 데이터를 텍스트 파일로 저장
2. 이 스크립트를 실행하여 이미지 생성

예시:
    python create_image_from_pixels.py output.txt output_image.png
"""

import sys
import numpy as np
from PIL import Image
import re

# 이미지 크기 설정 (Motion Estimation 설정과 동일해야 함)
IMG_W = 320
IMG_H = 240
TOTAL_PIXELS = IMG_W * IMG_H  # 76,800

def parse_pixel_data_from_text(text_content):
    """
    텍스트에서 픽셀 데이터 파싱
    
    입력 형식:
    - Space-separated pixel values (0-255)
    - Row-major order (320 pixels per row, 240 rows)
    - 예: "77 74 76 89 103 ..."
    """
    # 모든 숫자 추출 (공백, 줄바꿈으로 구분)
    # 정규표현식으로 0-255 범위의 숫자만 추출
    numbers = re.findall(r'\b(\d{1,3})\b', text_content)
    
    # 문자열을 정수로 변환
    pixels = []
    for num_str in numbers:
        pixel_value = int(num_str)
        if 0 <= pixel_value <= 255:
            pixels.append(pixel_value)
        else:
            print(f"Warning: Invalid pixel value {pixel_value}, skipping...")
    
    return pixels

def create_image_from_pixels(pixels, output_path, img_width=IMG_W, img_height=IMG_H):
    """
    픽셀 배열로부터 이미지 생성
    
    Args:
        pixels: 픽셀 값 리스트 (0-255)
        output_path: 출력 이미지 경로
        img_width: 이미지 너비 (기본값: 320)
        img_height: 이미지 높이 (기본값: 240)
    """
    # 픽셀 개수 확인
    expected_pixels = img_width * img_height
    actual_pixels = len(pixels)
    
    if actual_pixels < expected_pixels:
        print(f"Warning: Expected {expected_pixels} pixels, got {actual_pixels}")
        print(f"Padding with zeros...")
        # 부족한 픽셀은 0으로 채움
        pixels.extend([0] * (expected_pixels - actual_pixels))
    elif actual_pixels > expected_pixels:
        print(f"Warning: Expected {expected_pixels} pixels, got {actual_pixels}")
        print(f"Truncating to {expected_pixels} pixels...")
        pixels = pixels[:expected_pixels]
    
    # NumPy 배열로 변환 (Row-major order)
    pixel_array = np.array(pixels, dtype=np.uint8)
    
    # 이미지 크기로 reshape (Row-major: height x width)
    image_data = pixel_array.reshape(img_height, img_width)
    
    # PIL Image 생성 (Grayscale)
    image = Image.fromarray(image_data, mode='L')
    
    # 이미지 저장
    image.save(output_path)
    print(f"Image saved to: {output_path}")
    print(f"Image size: {img_width} x {img_height}")
    print(f"Mode: Grayscale (L)")
    
    return image

def read_from_file(input_file):
    """파일에서 데이터 읽기"""
    try:
        with open(input_file, 'r', encoding='utf-8') as f:
            content = f.read()
        return content
    except FileNotFoundError:
        print(f"Error: File '{input_file}' not found!")
        sys.exit(1)
    except Exception as e:
        print(f"Error reading file: {e}")
        sys.exit(1)

def read_from_stdin():
    """표준 입력에서 데이터 읽기"""
    print("Reading pixel data from stdin...")
    print("(Press Ctrl+D (Linux/Mac) or Ctrl+Z (Windows) to finish input)")
    content = sys.stdin.read()
    return content

def main():
    """메인 함수"""
    if len(sys.argv) < 2:
        print("Usage:")
        print("  python create_image_from_pixels.py <input_file> [output_image]")
        print("  python create_image_from_pixels.py <input_file> [output_image] [width] [height]")
        print("")
        print("Examples:")
        print("  python create_image_from_pixels.py output.txt output.png")
        print("  python create_image_from_pixels.py output.txt output.png 320 240")
        print("")
        print("Or read from stdin:")
        print("  cat output.txt | python create_image_from_pixels.py - output.png")
        sys.exit(1)
    
    input_source = sys.argv[1]
    
    # 입력 데이터 읽기
    if input_source == '-':
        text_content = read_from_stdin()
    else:
        text_content = read_from_file(input_source)
    
    # 출력 파일명 결정
    if len(sys.argv) >= 3:
        output_path = sys.argv[2]
    else:
        # 입력 파일명에서 확장자 변경
        if input_source == '-':
            output_path = 'output_image.png'
        else:
            output_path = input_source.rsplit('.', 1)[0] + '.png'
    
    # 이미지 크기 설정 (선택적)
    img_width = IMG_W
    img_height = IMG_H
    if len(sys.argv) >= 5:
        img_width = int(sys.argv[3])
        img_height = int(sys.argv[4])
    
    print(f"Parsing pixel data...")
    print(f"Input: {input_source}")
    print(f"Output: {output_path}")
    print(f"Image size: {img_width} x {img_height}")
    
    # 픽셀 데이터 파싱
    pixels = parse_pixel_data_from_text(text_content)
    
    print(f"Found {len(pixels)} pixel values")
    
    # 이미지 생성
    create_image_from_pixels(pixels, output_path, img_width, img_height)
    
    print("Done!")

if __name__ == '__main__':
    main()

