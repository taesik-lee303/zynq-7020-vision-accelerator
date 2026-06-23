#!/usr/bin/env python3
# -*- coding: utf-8 -*-

def compare_last_line(file1_path, file2_path):
    """마지막 줄을 자세히 비교합니다."""
    with open(file1_path, 'r', encoding='utf-8') as f1:
        lines1 = f1.readlines()
    
    with open(file2_path, 'r', encoding='utf-8') as f2:
        lines2 = f2.readlines()
    
    print(f"File 1 마지막 줄 (길이: {len(lines1[-1])}):")
    print(repr(lines1[-1]))
    print()
    print(f"File 2 마지막 줄 (길이: {len(lines2[-1])}):")
    print(repr(lines2[-1]))
    print()
    
    # 숫자만 추출하여 비교
    pixels1 = lines1[-1].strip().split()
    pixels2 = lines2[-1].strip().split()
    
    print(f"File 1 픽셀 개수: {len(pixels1)}")
    print(f"File 2 픽셀 개수: {len(pixels2)}")
    
    if pixels1 == pixels2:
        print("픽셀 값은 동일합니다!")
    else:
        print("픽셀 값이 다릅니다!")
        for i, (p1, p2) in enumerate(zip(pixels1, pixels2)):
            if p1 != p2:
                print(f"  열 {i}: {p1} vs {p2}")

if __name__ == "__main__":
    compare_last_line("uart_output.txt", "uaert_vitis_finn.txt")

