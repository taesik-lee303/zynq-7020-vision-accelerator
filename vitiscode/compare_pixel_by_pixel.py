#!/usr/bin/env python3
# -*- coding: utf-8 -*-

import sys

def compare_files_pixel_by_pixel(file1_path, file2_path):
    """두 파일을 픽셀 단위로 비교하여 차이점을 찾습니다."""
    try:
        with open(file1_path, 'r', encoding='utf-8') as f1:
            lines1 = f1.readlines()
        
        with open(file2_path, 'r', encoding='utf-8') as f2:
            lines2 = f2.readlines()
        
        print(f"File 1 ({file1_path}): {len(lines1)} lines")
        print(f"File 2 ({file2_path}): {len(lines2)} lines")
        print()
        
        differences = []
        
        # 각 라인 비교
        for line_idx in range(min(len(lines1), len(lines2))):
            line1 = lines1[line_idx].strip()
            line2 = lines2[line_idx].strip()
            
            # 공백으로 분리하여 숫자 리스트로 변환
            pixels1 = line1.split()
            pixels2 = line2.split()
            
            # 같은 행에서 다른 열 찾기
            row_diffs = []
            for col_idx in range(min(len(pixels1), len(pixels2))):
                if pixels1[col_idx] != pixels2[col_idx]:
                    row_diffs.append((col_idx, pixels1[col_idx], pixels2[col_idx]))
            
            if row_diffs:
                differences.append((line_idx + 1, row_diffs))
        
        # 결과 출력
        if differences:
            print(f"총 {len(differences)}개 행에서 차이가 발견되었습니다.\n")
            
            # 처음 10개 차이점 상세 출력
            for i, (row_num, row_diffs) in enumerate(differences[:10]):
                print(f"행 {row_num}: {len(row_diffs)}개 열에서 차이")
                print(f"  첫 10개 차이점:")
                for col_idx, val1, val2 in row_diffs[:10]:
                    print(f"    열 {col_idx}: {val1} vs {val2}")
                if len(row_diffs) > 10:
                    print(f"    ... 외 {len(row_diffs) - 10}개 차이점")
                print()
            
            if len(differences) > 10:
                print(f"... 외 {len(differences) - 10}개 행에서 차이 발견")
            
            # 통계
            total_diffs = sum(len(diffs) for _, diffs in differences)
            print(f"\n총 차이점: {total_diffs}개 픽셀")
            
        else:
            print("모든 행과 열의 숫자가 동일합니다!")
        
        # 파일 전체 해시 비교
        import hashlib
        hash1 = hashlib.md5(open(file1_path, 'rb').read()).hexdigest()
        hash2 = hashlib.md5(open(file2_path, 'rb').read()).hexdigest()
        
        print(f"\n파일 해시:")
        print(f"  File 1 MD5: {hash1}")
        print(f"  File 2 MD5: {hash2}")
        
        if hash1 == hash2:
            print("파일이 완전히 동일합니다!")
        else:
            print("파일이 다릅니다.")
            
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
    
    compare_files_pixel_by_pixel(file1, file2)

