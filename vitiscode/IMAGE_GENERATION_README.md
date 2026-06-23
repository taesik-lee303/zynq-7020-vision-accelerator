# Motion Estimation 결과 이미지 생성 가이드

Motion Estimation으로 생성된 픽셀 데이터를 이미지 파일로 변환하는 스크립트입니다.

## 📋 요구사항

```bash
pip install numpy pillow pyserial
```

또는

```bash
pip install -r requirements.txt
```

## 📁 파일 설명

### 1. `create_image_from_pixels.py`
**텍스트 파일에서 이미지 생성**

이미 저장된 픽셀 데이터 텍스트 파일을 읽어서 이미지로 변환합니다.

### 2. `capture_and_create_image.py`
**UART 출력을 직접 캡처하여 이미지 생성**

Vitis에서 실행 중인 프로그램의 UART 출력을 실시간으로 캡처하여 이미지를 생성합니다.

---

## 🚀 사용 방법

### 방법 1: 텍스트 파일에서 이미지 생성

#### Step 1: Vitis 출력을 텍스트 파일로 저장

Vitis에서 실행 후, UART 출력을 텍스트 파일로 저장합니다:
- 터미널에서 `>` 리다이렉션 사용
- 또는 출력을 복사하여 텍스트 파일에 붙여넣기

#### Step 2: 스크립트 실행

```bash
python create_image_from_pixels.py output.txt output_image.png
```

**파라미터:**
- `output.txt`: 픽셀 데이터가 포함된 텍스트 파일
- `output_image.png`: 생성될 이미지 파일명 (선택사항, 기본값: 입력파일명.png)

**예시:**
```bash
# 기본 사용
python create_image_from_pixels.py uart_output.txt

# 출력 파일명 지정
python create_image_from_pixels.py uart_output.txt result.png

# 이미지 크기 지정 (기본값: 320x240)
python create_image_from_pixels.py uart_output.txt result.png 320 240
```

**표준 입력 사용:**
```bash
cat uart_output.txt | python create_image_from_pixels.py - output.png
```

---

### 방법 2: UART에서 직접 캡처

#### Step 1: 시리얼 포트 확인

**Windows:**
```bash
# 장치 관리자에서 COM 포트 확인
# 또는 PowerShell에서:
[System.IO.Ports.SerialPort]::getportnames()
```

**Linux/Mac:**
```bash
ls /dev/ttyUSB* /dev/ttyACM*
# 또는
dmesg | grep tty
```

#### Step 2: 스크립트 실행

**Windows:**
```bash
python capture_and_create_image.py COM5 output.png
```

**Linux/Mac:**
```bash
python capture_and_create_image.py /dev/ttyUSB0 output.png
```

**동작 과정:**
1. 시리얼 포트 연결 (115200 baud)
2. "Motion Compensated Frame" 섹션 자동 감지
3. 픽셀 데이터 자동 수집
4. 이미지 파일 생성

---

## 📊 입력 데이터 형식

스크립트는 다음 형식의 데이터를 인식합니다:

```
==== Motion Compensated Frame (Full Frame - Simple Format) ====
Total pixels: 76800
Format: Space-separated pixel values (0-255)
Order: Row-major (320 pixels per row, 240 rows)

77 74 76 89 103 108 116 124 125 123 ...
[320개씩 한 줄, 총 240줄]
...
==== End of Motion Compensated Frame ====
```

**중요:**
- 픽셀 값은 0-255 범위의 정수
- Space-separated (공백으로 구분)
- Row-major order (행 우선 순서)
- 총 76,800개 픽셀 (320 × 240)

---

## 🖼️ 출력 이미지

- **형식**: PNG (Grayscale)
- **크기**: 320 × 240 픽셀 (기본값)
- **모드**: Grayscale (L)
- **픽셀 값**: 0-255 (검은색-흰색)

---

## 🔧 문제 해결

### 문제 1: "File not found"
- 텍스트 파일 경로 확인
- 상대 경로 대신 절대 경로 사용

### 문제 2: "Serial port error"
- 포트 번호 확인 (COM5, /dev/ttyUSB0 등)
- 다른 프로그램이 포트를 사용 중인지 확인
- 권한 확인 (Linux/Mac: `sudo` 또는 `usermod -a -G dialout $USER`)

### 문제 3: "Expected 76800 pixels, got X"
- 픽셀 데이터가 불완전함
- UART 출력이 잘렸을 수 있음
- 텍스트 파일에 전체 데이터가 포함되어 있는지 확인

### 문제 4: 이미지가 이상함
- 픽셀 데이터 순서 확인 (Row-major)
- 이미지 크기 확인 (320×240)
- 픽셀 값 범위 확인 (0-255)

---

## 📝 예시

### 전체 워크플로우

```bash
# 1. Vitis에서 프로그램 실행
#    → UART 출력이 "uart_output.txt"에 저장됨

# 2. 이미지 생성
python create_image_from_pixels.py uart_output.txt result.png

# 3. 이미지 확인
#    → result.png 파일이 생성됨
```

### 배치 처리 (여러 프레임)

```bash
# 여러 프레임 처리
for i in {1..10}; do
    python create_image_from_pixels.py frame_${i}.txt frame_${i}.png
done
```

---

## 💡 팁

1. **대용량 출력 처리**: UART 출력이 길 경우, 파일로 저장 후 처리하는 것이 안정적입니다.

2. **실시간 모니터링**: `capture_and_create_image.py`를 사용하면 실시간으로 이미지를 생성할 수 있습니다.

3. **이미지 품질 확인**: 생성된 이미지를 이미지 뷰어로 열어 Motion Compensation 결과를 확인하세요.

4. **비교 분석**: 원본 Current Frame과 Motion Compensated Frame을 비교하여 Motion Estimation 성능을 평가할 수 있습니다.

---

## 📚 관련 파일

- `motion_vitis_gemini.c`: Motion Estimation 실행 코드
- `create_image_from_pixels.py`: 텍스트 파일 → 이미지 변환
- `capture_and_create_image.py`: UART 캡처 → 이미지 변환

