#!/usr/bin/env python3
"""
텍스트 파일을 헤더 파일로 변환하는 스크립트
cur_data.txt와 ref_data.txt를 .h 파일로 변환
"""

import sys
import os

def convert_txt_to_header(txt_file, header_file, array_name):
    """
    텍스트 파일을 헤더 파일로 변환
    
    Args:
        txt_file: 입력 텍스트 파일 경로
        header_file: 출력 헤더 파일 경로
        array_name: 배열 이름
    """
    try:
        with open(txt_file, 'r') as f_in:
            lines = f_in.readlines()
        
        with open(header_file, 'w') as f_out:
            # 헤더 파일 시작
            f_out.write(f"// Generated from {txt_file}\n")
            f_out.write(f"// Array name: {array_name}\n")
            f_out.write(f"#ifndef {array_name.upper()}_H\n")
            f_out.write(f"#define {array_name.upper()}_H\n\n")
            f_out.write(f"static const uint8_t {array_name}[76800] = {{\n")
            
            # 데이터 라인 처리
            in_array = False
            for line in lines:
                # 주석 라인 건너뛰기
                if line.strip().startswith('//'):
                    continue
                
                # 배열 시작 확인
                if '{' in line:
                    in_array = True
                    # 첫 번째 라인에서 { 이후의 데이터 처리
                    if '{' in line and '}' not in line:
                        # { 제거하고 데이터만 추출
                        data_part = line.split('{', 1)[1].strip()
                        if data_part:
                            f_out.write(f"    {data_part}\n")
                    continue
                
                # 배열 내부 데이터
                if in_array:
                    # 배열 종료 확인
                    if '}' in line:
                        # } 이전의 데이터 처리
                        data_part = line.split('}', 1)[0].strip()
                        if data_part:
                            f_out.write(f"    {data_part}\n")
                        f_out.write("};\n")
                        break
                    else:
                        # 일반 데이터 라인
                        f_out.write(f"    {line.strip()}\n")
            
            f_out.write(f"\n#endif // {array_name.upper()}_H\n")
        
        print(f"Successfully converted {txt_file} to {header_file}")
        return True
        
    except Exception as e:
        print(f"Error converting {txt_file}: {e}")
        return False

def main():
    # 현재 디렉토리 기준 경로
    base_dir = os.path.dirname(os.path.abspath(__file__))
    docs_dir = os.path.join(base_dir, "..", "DOCS", "deeplearning")
    
    # 입력 파일 경로
    cur_txt = os.path.join(docs_dir, "cur_data.txt")
    ref_txt = os.path.join(docs_dir, "ref_data.txt")
    
    # 출력 파일 경로 (vitiscode 디렉토리에 생성)
    output_dir = os.path.join(base_dir)
    cur_header = os.path.join(output_dir, "cur_data.h")
    ref_header = os.path.join(output_dir, "ref_data.h")
    
    # 변환 실행
    success = True
    success &= convert_txt_to_header(cur_txt, cur_header, "cur_data")
    success &= convert_txt_to_header(ref_txt, ref_header, "ref_data")
    
    if success:
        print("\nConversion complete!")
        print(f"Header files created:")
        print(f"  - {cur_header}")
        print(f"  - {ref_header}")
        print("\nUsage:")
        print("  #include \"cur_data.h\"")
        print("  #include \"ref_data.h\"")
    else:
        print("\nConversion failed!")
        sys.exit(1)

if __name__ == "__main__":
    main()

