# 텍스트 파일 데이터 사용 가이드

**작성 일시**: 2025년 12월 11일

---

## 📋 개요

텍스트 파일(`cur_data.txt`, `ref_data.txt`)에 저장된 프레임 데이터를 Vitis C 코드에서 사용하는 방법입니다.

---

## ✅ 방법 1: 헤더 파일로 변환 (권장)

### 1.1 헤더 파일 생성

**스크립트 실행**:
```bash
cd vitiscode
python convert_txt_to_header.py
```

**생성된 파일**:
- `vitiscode/cur_data.h`
- `vitiscode/ref_data.h`

### 1.2 코드에서 사용

**파일**: `motion_vitis_with_txt_data.c`

```c
#include "cur_data.h"
#include "ref_data.h"

// cur_data와 ref_data 배열이 자동으로 사용 가능
```

**장점**:
- 컴파일 타임에 데이터 포함
- 파일 I/O 불필요
- 빠른 실행 속도

---

## 📝 방법 2: 파일에서 읽기 (선택)

**파일**: `motion_vitis_with_file_data.c`

**주의사항**:
- Vitis에서 파일 I/O가 제한적일 수 있음
- SD 카드나 파일 시스템 필요
- 파일 경로 설정 필요

---

## 🔧 사용 방법

### Step 1: 헤더 파일 생성

```bash
cd vitiscode
python convert_txt_to_header.py
```

### Step 2: 코드 컴파일

`motion_vitis_with_txt_data.c` 파일을 사용하여 컴파일

### Step 3: 실행

프로그램 실행 시 텍스트 파일의 데이터가 자동으로 사용됨

---

## 📊 데이터 확인

코드 실행 시 다음 메시지로 데이터가 로드되었는지 확인:

```
Frame data from text files:
  cur_data[0-9]: 77 74 76 89 103 108 116 124 125 123
  ref_data[0-9]: 0 77 74 76 89 103 108 116 124 125
```

---

## ⚠️ 주의사항

1. **배열 크기**: 텍스트 파일의 배열 크기가 76800 (320×240)인지 확인
2. **데이터 형식**: uint8_t 형식 (0-255 범위)
3. **헤더 파일 위치**: Vitis 프로젝트의 include 경로에 있어야 함

---

## 🔄 헤더 파일 재생성

텍스트 파일이 수정된 경우:

```bash
python convert_txt_to_header.py
```

헤더 파일이 자동으로 업데이트됩니다.

---

**작성자**: PL 담당

