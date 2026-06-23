#!/usr/bin/env python3
# -*- coding: utf-8 -*-

import sys

def compare_files(file1_path, file2_path):
    """두 파일을 비교하여 차이점을 찾습니다."""
    try:
        with open(file1_path, 'r', encoding='utf-8') as f1:
            lines1 = f1.readlines()
        
        with open(file2_path, 'r', encoding='utf-8') as f2:
            lines2 = f2.readlines()
        
        print(f"File 1 ({file1_path}): {len(lines1)} lines")
        print(f"File 2 ({file2_path}): {len(lines2)} lines")
        print()
        
        # 라인 수 비교
        if len(lines1) != len(lines2):
            print(f"Line count differs: {len(lines1)} vs {len(lines2)}")
            min_lines = min(len(lines1), len(lines2))
        else:
            min_lines = len(lines1)
        
        # 각 라인 비교
        differences = []
        for i in range(min_lines):
            if lines1[i] != lines2[i]:
                differences.append(i + 1)  # 1-based line number
        
        if differences:
            print(f"Found {len(differences)} different lines:")
            print(f"Different line numbers: {differences[:20]}")  # 처음 20개만 출력
            
            # 첫 번째 차이점 상세 출력
            if differences:
                line_num = differences[0]
                print(f"\nFirst difference at line {line_num}:")
                print(f"File 1: {lines1[line_num-1][:100]}...")
                print(f"File 2: {lines2[line_num-1][:100]}...")
                
                # 실제 차이점 찾기
                line1 = lines1[line_num-1].strip()
                line2 = lines2[line_num-1].strip()
                
                # 공백으로 분리하여 비교
                tokens1 = line1.split()
                tokens2 = line2.split()
                
                if len(tokens1) != len(tokens2):
                    print(f"Token count differs: {len(tokens1)} vs {len(tokens2)}")
                else:
                    diff_tokens = []
                    for j, (t1, t2) in enumerate(zip(tokens1, tokens2)):
                        if t1 != t2:
                            diff_tokens.append((j, t1, t2))
                    if diff_tokens:
                        print(f"Token differences (first 10): {diff_tokens[:10]}")
        else:
            print("All lines are identical!")
        
        # 파일 전체 해시 비교
        import hashlib
        hash1 = hashlib.md5(open(file1_path, 'rb').read()).hexdigest()
        hash2 = hashlib.md5(open(file2_path, 'rb').read()).hexdigest()
        
        print(f"\nFile 1 MD5: {hash1}")
        print(f"File 2 MD5: {hash2}")
        
        if hash1 == hash2:
            print("Files are byte-by-byte identical!")
        else:
            print("Files differ (could be whitespace, encoding, or content)")
            
    except Exception as e:
        print(f"Error: {e}")
        import traceback
        traceback.print_exc()

if __name__ == "__main__":
    file1 = "uart_output.txt"
    file2 = "uaert_vitis_finn.txt"
    
    if len(sys.argv) > 1:
        file1 = sys.argv[1]
    if len(sys.argv) > 2:
        file2 = sys.argv[2]
    
    compare_files(file1, file2)

