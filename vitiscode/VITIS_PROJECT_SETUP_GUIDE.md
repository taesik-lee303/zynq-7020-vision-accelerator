# Vitis 프로젝트 설정 가이드 - ME_new.xpr

**작성 일시**: 2025년 12월 18일  
**프로젝트**: ME_new.xpr  
**목적**: Vitis 소프트웨어 프로젝트에 필요한 파일 정리

---

## 📋 필수 파일 목록

### 1. 메인 소스 파일 (필수)

**파일**: `motion_vitis_with_txt_data.c`
- **위치**: Vitis 프로젝트의 `src/` 폴더
- **설명**: ME_new.xpr에 맞게 수정된 메인 소스 파일
- **특징**:
  - `DMA_OUT_ID`가 `XPAR_AXI_DMA_OUT_DEVICE_ID`로 수정됨
  - `cur_data.h`와 `ref_data.h`를 include
  - 헤더 파일의 const 배열을 수정 가능한 버퍼로 복사

### 2. 헤더 파일 (필수)

**파일 1**: `cur_data.h`
- **위치**: Vitis 프로젝트의 `src/` 폴더 (또는 include 경로)
- **설명**: Current Frame 데이터 배열 (320×240 = 76,800 픽셀)
- **크기**: 약 354KB

**파일 2**: `ref_data.h`
- **위치**: Vitis 프로젝트의 `src/` 폴더 (또는 include 경로)
- **설명**: Reference Frame 데이터 배열 (320×240 = 76,800 픽셀)
- **크기**: 약 354KB

---

## 🔧 Vitis 프로젝트 설정 단계

### Step 1: 하드웨어 Export (Vivado)

1. **Vivado에서 ME_new.xpr 프로젝트 열기**
2. **File** → **Export** → **Export Hardware**
3. **Include bitstream** 체크
4. Export 경로 선택 (예: `ME_new.xpr/ME/ME.sdk/`)
5. **OK** 클릭하여 `.xsa` 파일 생성

### Step 2: Vitis 프로젝트 생성

1. **Vitis 실행**
2. **File** → **New** → **Application Project**
3. **Platform**: 
   - **Create from hardware (XSA)** 선택
   - 생성된 `.xsa` 파일 선택
4. **Application project name**: `motion_estimation_app`
5. **Domain**: `standalone` (또는 `freertos`)
6. **Language**: C
7. **Next** → **Next** → **Finish**

### Step 3: 소스 파일 추가

#### 방법 A: 파일 복사 (권장)

1. **Vitis 프로젝트 탐색기에서 `motion_estimation_app/src/` 폴더 우클릭**
2. **Import Sources...** 선택
3. **Browse...** 클릭하여 다음 파일들 선택:
   - `vitiscode/motion_vitis_with_txt_data.c`
   - `vitiscode/cur_data.h`
   - `vitiscode/ref_data.h`
4. **Finish** 클릭

#### 방법 B: 직접 복사

1. Windows 탐색기에서 다음 파일들을 복사:
   ```
   vitiscode/motion_vitis_with_txt_data.c
   vitiscode/cur_data.h
   vitiscode/ref_data.h
   ```
2. Vitis 프로젝트의 `src/` 폴더에 붙여넣기:
   ```
   motion_estimation_app/src/motion_vitis_with_txt_data.c
   motion_estimation_app/src/cur_data.h
   motion_estimation_app/src/ref_data.h
   ```

### Step 4: 기본 파일 제거 (선택)

Vitis가 자동 생성한 `helloworld.c` 같은 기본 파일이 있다면:
1. **프로젝트 탐색기에서 기본 파일 우클릭**
2. **Delete** 선택
3. **OK** 클릭

### Step 5: 프로젝트 설정 확인

1. **프로젝트 탐색기에서 `motion_estimation_app` 우클릭**
2. **Properties** 선택
3. **C/C++ Build** → **Settings** 확인:
   - **Tool Settings** → **ARM v7 gcc compiler** → **Directories**
   - Include 경로에 `src/` 폴더가 포함되어 있는지 확인

---

## 📁 최종 프로젝트 구조

```
motion_estimation_app/
├── src/
│   ├── motion_vitis_with_txt_data.c  ← 메인 소스 파일
│   ├── cur_data.h                     ← Current Frame 데이터
│   └── ref_data.h                     ← Reference Frame 데이터
├── Debug/                              ← 빌드 출력
└── motion_estimation_app.prj          ← 프로젝트 파일
```

---

## ✅ 빌드 및 실행

### 1. 빌드

1. **프로젝트 탐색기에서 `motion_estimation_app` 우클릭**
2. **Build Project** 선택
3. 빌드 완료까지 대기

### 2. 하드웨어 연결

1. **Zynq-7020 보드와 PC 연결** (USB 케이블)
2. **Vitis에서 하드웨어 타겟 설정**:
   - **Window** → **Show View** → **Target Connections**
   - 하드웨어 서버 연결 확인

### 3. 실행

1. **프로젝트 탐색기에서 `motion_estimation_app` 우클릭**
2. **Run As** → **Launch on Hardware (System Debugger)** 선택
3. 콘솔에서 출력 확인

---

## 🔍 문제 해결

### 문제 1: 헤더 파일을 찾을 수 없음

**에러 메시지**:
```
fatal error: cur_data.h: No such file or directory
```

**해결 방법**:
1. **프로젝트 Properties** → **C/C++ Build** → **Settings**
2. **Tool Settings** → **ARM v7 gcc compiler** → **Directories**
3. **Add...** 클릭하여 `src/` 폴더 경로 추가

### 문제 2: xparameters.h를 찾을 수 없음

**에러 메시지**:
```
fatal error: xparameters.h: No such file or directory
```

**해결 방법**:
- 이 파일은 Vitis가 자동 생성합니다
- **Platform 프로젝트가 올바르게 생성되었는지 확인**
- **Export Hardware가 완료되었는지 확인**

### 문제 3: DMA Device ID 오류

**에러 메시지**:
```
undefined reference to 'XPAR_AXI_DMA_OUT_DEVICE_ID'
```

**해결 방법**:
- `motion_vitis_with_txt_data.c`가 최신 버전인지 확인
- `DMA_OUT_ID`가 `XPAR_AXI_DMA_OUT_DEVICE_ID`로 설정되어 있는지 확인

---

## 📝 참고 사항

### 대체 소스 파일

다른 버전의 소스 파일들:
- `motion_vitis_fixed.c`: 더미 데이터 사용 버전
- `motion_vitis_with_file_data.c`: 파일에서 데이터 읽기 버전
- `motion_vitis_with_output.c`: 출력 결과 상세 표시 버전

**권장**: `motion_vitis_with_txt_data.c` 사용 (ME_new.xpr에 최적화됨)

### 헤더 파일 생성

새로운 데이터로 헤더 파일을 생성하려면:
```bash
python convert_txt_to_header.py cur_data.txt cur_data.h
python convert_txt_to_header.py ref_data.txt ref_data.h
```

---

## 🎯 체크리스트

Vitis 프로젝트 설정 완료 확인:

- [ ] Vivado에서 Export Hardware 완료 (`.xsa` 파일 생성)
- [ ] Vitis에서 Application Project 생성 완료
- [ ] `motion_vitis_with_txt_data.c` 파일 추가 완료
- [ ] `cur_data.h` 파일 추가 완료
- [ ] `ref_data.h` 파일 추가 완료
- [ ] 기본 파일 (helloworld.c 등) 제거 완료
- [ ] 프로젝트 빌드 성공
- [ ] 하드웨어 연결 확인
- [ ] 실행 및 출력 확인

---

**작성자**: PL 담당  
**다음 단계**: Vitis 프로젝트 생성 후 빌드 및 실행 테스트

