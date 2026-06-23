#!/usr/bin/env python3
# -*- coding: utf-8 -*-

def check_specific_position(file1_path, file2_path, row, col):
    """특정 행과 열의 숫자를 비교합니다."""
    try:
        with open(file1_path, 'r', encoding='utf-8') as f1:
            lines1 = f1.readlines()
        
        with open(file2_path, 'r', encoding='utf-8') as f2:
            lines2 = f2.readlines()
        
        # 행 인덱스는 0-based이므로 row-1
        if row > len(lines1) or row > len(lines2):
            print(f"행 {row}는 파일 범위를 벗어났습니다.")
            print(f"File 1: {len(lines1)}줄, File 2: {len(lines2)}줄")
            return
        
        line1 = lines1[row-1].strip().split()
        line2 = lines2[row-1].strip().split()
        
        # 열 인덱스도 0-based이므로 col-1
        if col > len(line1) or col > len(line2):
            print(f"열 {col}는 해당 행의 범위를 벗어났습니다.")
            print(f"행 {row} - File 1: {len(line1)}개 숫자, File 2: {len(line2)}개 숫자")
            return
        
        val1 = line1[col-1]
        val2 = line2[col-1]
        
        print(f"행 {row}, 열 {col} 비교:")
        print(f"  File 1 ({file1_path}): {val1}")
        print(f"  File 2 ({file2_path}): {val2}")
        
        if val1 == val2:
            print(f"  [동일] 동일합니다!")
        else:
            print(f"  [다름] 다릅니다!")
        
    except Exception as e:
        print(f"Error: {e}")
        import traceback
        traceback.print_exc()

def check_all_positions(file1_path, file2_path):
    """모든 행과 열의 숫자를 비교하여 다른 위치를 찾습니다."""
    try:
        with open(file1_path, 'r', encoding='utf-8') as f1:
            lines1 = f1.readlines()
        
        with open(file2_path, 'r', encoding='utf-8') as f2:
            lines2 = f2.readlines()
        
        differences = []
        
        for row_idx in range(min(len(lines1), len(lines2))):
            line1 = lines1[row_idx].strip().split()
            line2 = lines2[row_idx].strip().split()
            
            for col_idx in range(min(len(line1), len(line2))):
                if line1[col_idx] != line2[col_idx]:
                    differences.append((row_idx + 1, col_idx + 1, line1[col_idx], line2[col_idx]))
        
        if differences:
            print(f"총 {len(differences)}개 위치에서 차이가 발견되었습니다:\n")
            for row, col, val1, val2 in differences[:20]:  # 처음 20개만 출력
                print(f"  행 {row}, 열 {col}: {val1} vs {val2}")
            if len(differences) > 20:
                print(f"  ... 외 {len(differences) - 20}개 차이점")
        else:
            print("모든 행과 열의 숫자가 동일합니다!")
        
    except Exception as e:
        print(f"Error: {e}")
        import traceback
        traceback.print_exc()

if __name__ == "__main__":
    import sys
    
    file1 = "uart_output.txt"
    file2 = "uaert_vitis_finn.txt"
    
    # 특정 위치 확인
    if len(sys.argv) >= 3:
        try:
            row = int(sys.argv[1])
            col = int(sys.argv[2])
            check_specific_position(file1, file2, row, col)
        except ValueError:
            print("사용법: python check_specific_position.py [행] [열]")
            print("예: python check_specific_position.py 123 72")
    else:
        # 모든 위치 확인
        print("모든 행과 열을 비교합니다...\n")
        check_all_positions(file1, file2)
        
        # 예시로 123행 72열 확인
        print("\n" + "="*50)
        print("예시: 123행 72열 확인")
        print("="*50)
        check_specific_position(file1, file2, 123, 72)

