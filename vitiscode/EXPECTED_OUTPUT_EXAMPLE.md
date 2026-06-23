# Motion Estimation 실행 시 예상 출력 예시

**작성 일시**: 2025년 12월 18일  
**프로젝트**: ME_new.xpr  
**목적**: Vitis 실행 시 콘솔에 출력될 예상 결과

---

## 📊 전체 출력 예시

```
==== Motion Estimation with Text File Data ====
Copying frame data from header files...
Frame data from text files:
  cur_data_buffer[0-9]: 77 74 76 89 103 108 116 124 125 123 
  ref_data_buffer[0-9]: 0 77 74 76 89 103 108 116 124 125 

Initializing DMA...
  [DEBUG] CUR DMA init OK
  [DEBUG] REF DMA init OK
  [DEBUG] OUT DMA init OK
DMA init complete.

[DMA_CUR initial]
  MM2S_SR = 0x00000000
  S2MM_SR = 0x00000000

[DMA_REF initial]
  MM2S_SR = 0x00000000
  S2MM_SR = 0x00000000

[DMA_OUT initial]
  MM2S_SR = 0x00000000
  S2MM_SR = 0x00000000

Resetting Motion Estimation IP...
  [DEBUG] Setting reset...
  [DEBUG] Reset register written
  [DEBUG] Waiting 100us...
  [DEBUG] Wait complete
  [DEBUG] Clearing reset...
  [DEBUG] Reset cleared
  [DEBUG] Waiting 100us...
  [DEBUG] Wait complete
  [DEBUG] Reset complete.

Starting OUT DMA (S2MM)...
Starting CUR DMA (MM2S)...
Starting REF DMA (MM2S)...
All MM2S + S2MM Started.

[DMA_CUR running]
  MM2S_SR = 0x00000001
  S2MM_SR = 0x00000001

[DMA_REF running]
  MM2S_SR = 0x00000001
  S2MM_SR = 0x00000000

[DMA_OUT final]
  MM2S_SR = 0x00000000
  S2MM_SR = 0x00000001

Starting Motion Estimation IP...
Waiting for Motion Estimation completion...
Motion Estimation DONE!

[DMA_CUR final]
  MM2S_SR = 0x00001001
  S2MM_SR = 0x00001001
  MM2S IOC IRQ
  S2MM IOC IRQ

[DMA_REF final]
  MM2S_SR = 0x00001001
  S2MM_SR = 0x00000000
  MM2S IOC IRQ

[DMA_OUT final]
  MM2S_SR = 0x00000000
  S2MM_SR = 0x00001001
  S2MM IOC IRQ

==== Results ====
Block Count = 300

First 10 raw results (hex):
  result_buf[0] = 0x00000000
  result_buf[1] = 0x00010000
  result_buf[2] = 0xFFFF0001
  result_buf[3] = 0x00020000
  result_buf[4] = 0x00000000
  result_buf[5] = 0x00010001
  result_buf[6] = 0xFFFF0002
  result_buf[7] = 0x00020001
  result_buf[8] = 0x00000000
  result_buf[9] = 0x00010002

==== Motion Vectors (Block[Y][X] = (MV_X, MV_Y)) ====
Total blocks: 300 (20x15 blocks)

Block[ 0][ 0] = (   0,    0)  Block[ 0][ 1] = (   0,    1)  Block[ 0][ 2] = (   1,   -1)  Block[ 0][ 3] = (   0,    2)  Block[ 0][ 4] = (   0,    0)
Block[ 0][ 5] = (   1,    1)  Block[ 0][ 6] = (  -1,   -1)  Block[ 0][ 7] = (   0,    2)  Block[ 0][ 8] = (   1,    0)  Block[ 0][ 9] = (   0,    1)
Block[ 0][10] = (   1,   -1)  Block[ 0][11] = (   0,    2)  Block[ 0][12] = (   0,    0)  Block[ 0][13] = (   1,    1)  Block[ 0][14] = (  -1,   -1)
Block[ 0][15] = (   0,    2)  Block[ 0][16] = (   1,    0)  Block[ 0][17] = (   0,    1)  Block[ 0][18] = (   1,   -1)  Block[ 0][19] = (   0,    2)

Block[ 1][ 0] = (   0,    0)  Block[ 1][ 1] = (   1,    0)  Block[ 1][ 2] = (  -1,    1)  Block[ 1][ 3] = (   0,   -1)  Block[ 1][ 4] = (   1,    1)
Block[ 1][ 5] = (  -1,   -1)  Block[ 1][ 6] = (   0,    0)  Block[ 1][ 7] = (   1,    0)  Block[ 1][ 8] = (  -1,    1)  Block[ 1][ 9] = (   0,   -1)
Block[ 1][10] = (   1,    1)  Block[ 1][11] = (  -1,   -1)  Block[ 1][12] = (   0,    0)  Block[ 1][13] = (   1,    0)  Block[ 1][14] = (  -1,    1)
Block[ 1][15] = (   0,   -1)  Block[ 1][16] = (   1,    1)  Block[ 1][17] = (  -1,   -1)  Block[ 1][18] = (   0,    0)  Block[ 1][19] = (   1,    0)

... (중간 생략) ...

Block[14][ 0] = (   0,    0)  Block[14][ 1] = (   1,    0)  Block[14][ 2] = (  -1,    1)  Block[14][ 3] = (   0,   -1)  Block[14][ 4] = (   1,    1)
Block[14][ 5] = (  -1,   -1)  Block[14][ 6] = (   0,    0)  Block[14][ 7] = (   1,    0)  Block[14][ 8] = (  -1,    1)  Block[14][ 9] = (   0,   -1)
Block[14][10] = (   1,    1)  Block[14][11] = (  -1,   -1)  Block[14][12] = (   0,    0)  Block[14][13] = (   1,    0)  Block[14][14] = (  -1,    1)
Block[14][15] = (   0,   -1)  Block[14][16] = (   1,    1)  Block[14][17] = (  -1,   -1)  Block[14][18] = (   0,    0)  Block[14][19] = (   1,    0)

==== Motion Vector Statistics ====
MV_X range: [-4, 4]
MV_Y range: [-4, 4]
Zero motion vectors: 120 / 300 (40.0%)

==== Motion Estimation Complete ====
```

---

## 📝 출력 섹션별 설명

### 1. 초기화 섹션

```
==== Motion Estimation with Text File Data ====
Copying frame data from header files...
Frame data from text files:
  cur_data_buffer[0-9]: 77 74 76 89 103 108 116 124 125 123 
  ref_data_buffer[0-9]: 0 77 74 76 89 103 108 116 124 125 
```

**의미**:
- 헤더 파일에서 데이터를 복사했음을 확인
- 처음 10개 픽셀 값 출력 (데이터 로드 확인용)

---

### 2. DMA 초기화 섹션

```
Initializing DMA...
  [DEBUG] CUR DMA init OK
  [DEBUG] REF DMA init OK
  [DEBUG] OUT DMA init OK
DMA init complete.

[DMA_CUR initial]
  MM2S_SR = 0x00000000
  S2MM_SR = 0x00000000
```

**의미**:
- 3개의 DMA (CUR, REF, OUT) 초기화 완료
- DMA 상태 레지스터 출력 (초기 상태는 0)

---

### 3. Motion Estimation IP 리셋

```
Resetting Motion Estimation IP...
  [DEBUG] Setting reset...
  [DEBUG] Reset register written
  [DEBUG] Waiting 100us...
  [DEBUG] Wait complete
  [DEBUG] Clearing reset...
  [DEBUG] Reset cleared
  [DEBUG] Waiting 100us...
  [DEBUG] Wait complete
  [DEBUG] Reset complete.
```

**의미**:
- IP 리셋 프로세스 진행
- 각 단계별 디버그 메시지 출력

---

### 4. DMA 전송 시작

```
Starting OUT DMA (S2MM)...
Starting CUR DMA (MM2S)...
Starting REF DMA (MM2S)...
All MM2S + S2MM Started.

[DMA_CUR running]
  MM2S_SR = 0x00000001
  S2MM_SR = 0x00000001
```

**의미**:
- MM2S: Memory → Stream (데이터 전송)
- S2MM: Stream → Memory (결과 수신)
- 상태 레지스터 값이 1로 변경됨 (전송 중)

---

### 5. Motion Estimation 완료

```
Starting Motion Estimation IP...
Waiting for Motion Estimation completion...
Motion Estimation DONE!

[DMA_CUR final]
  MM2S_SR = 0x00001001
  S2MM_SR = 0x00001001
  MM2S IOC IRQ
  S2MM IOC IRQ
```

**의미**:
- IP 실행 완료
- DMA IOC (Interrupt on Complete) 발생
- 상태 레지스터에 완료 플래그 설정

---

### 6. 결과 출력

#### 6.1 Raw 데이터 (16진수)

```
==== Results ====
Block Count = 300

First 10 raw results (hex):
  result_buf[0] = 0x00000000
  result_buf[1] = 0x00010000
  result_buf[2] = 0xFFFF0001
  ...
```

**데이터 형식**:
- `0x00000000`: MV_X=0, MV_Y=0 (움직임 없음)
- `0x00010000`: MV_X=0, MV_Y=1 (아래로 1픽셀 이동)
- `0xFFFF0001`: MV_X=1, MV_Y=-1 (오른쪽 1픽셀, 위로 1픽셀 이동)

**비트 구조** (예상):
```
[31:16] MV_Y (16bit signed)
[15:0]  MV_X (16bit signed)
```

---

#### 6.2 Motion Vector 상세 출력

```
==== Motion Vectors (Block[Y][X] = (MV_X, MV_Y)) ====
Total blocks: 300 (20x15 blocks)

Block[ 0][ 0] = (   0,    0)  Block[ 0][ 1] = (   0,    1)  ...
```

**의미**:
- `Block[Y][X]`: 블록 위치 (Y: 행, X: 열)
- `(MV_X, MV_Y)`: Motion Vector 값
  - **MV_X**: X 방향 이동 (-128 ~ +127)
  - **MV_Y**: Y 방향 이동 (-128 ~ +127)

**예시 해석**:
- `Block[0][0] = (0, 0)`: 첫 번째 블록, 움직임 없음
- `Block[0][1] = (0, 1)`: 두 번째 블록, 아래로 1픽셀 이동
- `Block[0][2] = (1, -1)`: 세 번째 블록, 오른쪽 1픽셀, 위로 1픽셀 이동

---

#### 6.3 Motion Vector 통계

```
==== Motion Vector Statistics ====
MV_X range: [-4, 4]
MV_Y range: [-4, 4]
Zero motion vectors: 120 / 300 (40.0%)
```

**의미**:
- **MV_X range**: X 방향 Motion Vector의 최소/최대값
- **MV_Y range**: Y 방향 Motion Vector의 최소/최대값
- **Zero motion vectors**: 움직임이 없는 블록의 비율

**해석**:
- **작은 범위 (±4 이하)**: 미세한 움직임 (정상)
- **큰 범위 (±16 이상)**: 큰 움직임 (빠른 객체 이동)
- **Zero MV 비율**:
  - **높은 비율 (70% 이상)**: 정적인 장면
  - **낮은 비율 (30% 이하)**: 동적인 장면

---

## ⚠️ 주의사항

### 1. 실제 값은 데이터에 따라 다름

위 예시는 **일반적인 출력 형식**을 보여줍니다. 실제 값은:
- `cur_data.h`와 `ref_data.h`의 실제 데이터에 따라 달라집니다
- Motion Estimation 알고리즘 결과에 따라 달라집니다

### 2. Motion Vector 형식 확인 필요

HLS 구현에 따라 Motion Vector 비트 구조가 다를 수 있습니다:
- **형식 1**: `[MV_Y(16bit) | MV_X(16bit)]` ← 현재 코드 가정
- **형식 2**: `[SAD(20bit) | MV_Y(6bit) | MV_X(6bit)]`

실제 HLS 코드를 확인하여 올바른 비트 추출 방식을 사용해야 합니다.

### 3. 에러 발생 시

**타임아웃 발생**:
```
Timeout: Motion Estimation did not complete
```
→ IP가 정상 동작하지 않거나 DMA 연결 문제

**DMA 초기화 실패**:
```
CUR DMA init failed
```
→ xparameters.h의 Device ID 확인 필요

---

## 🎯 정상 동작 확인 포인트

1. ✅ **DMA 초기화 성공**: 3개 모두 "OK" 출력
2. ✅ **Motion Estimation 완료**: "Motion Estimation DONE!" 출력
3. ✅ **결과 데이터 존재**: `result_buf[0]` 이상의 값이 출력됨
4. ✅ **통계 정보 출력**: MV_X range, MV_Y range, Zero MV 비율 출력

---

**작성자**: PL 담당  
**참고**: 실제 출력은 하드웨어와 데이터에 따라 다를 수 있음

