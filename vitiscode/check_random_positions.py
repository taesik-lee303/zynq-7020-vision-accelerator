#!/usr/bin/env python3
# -*- coding: utf-8 -*-

import random

def check_random_positions(file1_path, file2_path, num_samples=1000):
    """랜덤하게 선택한 위치들의 숫자를 비교합니다."""
    try:
        with open(file1_path, 'r', encoding='utf-8') as f1:
            lines1 = f1.readlines()
        
        with open(file2_path, 'r', encoding='utf-8') as f2:
            lines2 = f2.readlines()
        
        print(f"File 1 ({file1_path}): {len(lines1)} lines")
        print(f"File 2 ({file2_path}): {len(lines2)} lines")
        print(f"랜덤하게 {num_samples}개 위치를 샘플링하여 비교합니다...\n")
        
        # 각 행의 열 개수 확인
        line_lengths = []
        for i in range(len(lines1)):
            pixels = lines1[i].strip().split()
            line_lengths.append(len(pixels))
        
        total_positions = sum(line_lengths)
        print(f"총 픽셀 수: {total_positions}개")
        print()
        
        # 랜덤 위치 생성
        differences = []
        matches = 0
        
        # 각 행에서 랜덤하게 열 선택
        for _ in range(num_samples):
            row = random.randint(1, len(lines1))
            col = random.randint(1, line_lengths[row-1])
            
            line1 = lines1[row-1].strip().split()
            line2 = lines2[row-1].strip().split()
            
            if col > len(line1) or col > len(line2):
                continue
            
            val1 = line1[col-1]
            val2 = line2[col-1]
            
            if val1 == val2:
                matches += 1
            else:
                differences.append((row, col, val1, val2))
        
        # 결과 출력
        print(f"샘플링 결과:")
        print(f"  동일한 위치: {matches}개")
        print(f"  다른 위치: {len(differences)}개")
        print()
        
        if differences:
            print(f"차이가 발견된 위치 (최대 20개):")
            for row, col, val1, val2 in differences[:20]:
                print(f"  행 {row}, 열 {col}: {val1} vs {val2}")
            if len(differences) > 20:
                print(f"  ... 외 {len(differences) - 20}개 차이점")
        else:
            print("샘플링한 모든 위치에서 숫자가 동일합니다!")
        
        # 통계
        match_rate = (matches / num_samples) * 100
        print(f"\n일치율: {match_rate:.2f}%")
        
    except Exception as e:
        print(f"Error: {e}")
        import traceback
        traceback.print_exc()

if __name__ == "__main__":
    import sys
    
    file1 = "uart_output.txt"
    file2 = "uaert_vitis_finn.txt"
    
    num_samples = 1000
    if len(sys.argv) > 1:
        try:
            num_samples = int(sys.argv[1])
        except ValueError:
            pass
    
    check_random_positions(file1, file2, num_samples)

