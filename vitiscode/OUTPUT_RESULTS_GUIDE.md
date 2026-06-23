# Motion Estimation 출력 결과 가이드

**작성 일시**: 2025년 12월 11일

---

## 📊 출력 결과 형식

### 결과 데이터 구조

**`result_buf[OUT_BLOCKS]`**: 각 블록의 Motion Vector 정보
- **크기**: `OUT_BLOCKS` (300개, 320×240 해상도 기준)
- **데이터 형식**: `uint32_t` (32bit per block)
- **내용**: Motion Vector (MV_X, MV_Y)

### Motion Vector 형식

**32bit 데이터 구조**:
```
[31:16] MV_Y (16bit signed)
[15:0]  MV_X (16bit signed)
```

또는 HLS 구현에 따라:
```
[31:12] SAD (20bit)
[11:6]  MV_Y (6bit signed)
[5:0]   MV_X (6bit signed)
```

---

## 🔍 출력 내용

### 1. Raw 데이터 출력

**형식**:
```
First 10 raw results (hex):
  result_buf[0] = 0x12345678
  result_buf[1] = 0xABCDEF00
  ...
```

### 2. Motion Vector 상세 출력

**형식**:
```
==== Motion Vectors (Block[Y][X] = (MV_X, MV_Y)) ====
Total blocks: 300 (20x15 blocks)

Block[ 0][ 0] = (   0,    0)  Block[ 0][ 1] = (   1,   -1)  ...
Block[ 0][ 5] = (   2,   -2)  ...
...
```

**설명**:
- `Block[Y][X]`: 블록 위치 (Y: 행, X: 열)
- `MV_X`: Motion Vector X 방향 (-128 ~ +127)
- `MV_Y`: Motion Vector Y 방향 (-128 ~ +127)

### 3. Motion Vector 통계

**출력 내용**:
```
==== Motion Vector Statistics ====
MV_X range: [-16, 16]
MV_Y range: [-16, 16]
Zero motion vectors: 150 / 300 (50.0%)
```

**통계 항목**:
- **MV_X range**: X 방향 Motion Vector의 최소/최대값
- **MV_Y range**: Y 방향 Motion Vector의 최소/최대값
- **Zero motion vectors**: 움직임이 없는 블록의 비율

---

## 💾 결과를 파일로 저장

### 방법 1: Vitis Serial Terminal에서 복사

**단계**:
1. Serial Terminal에서 출력 결과 복사
2. 텍스트 파일로 저장

### 방법 2: 파일 시스템 사용 (SD 카드 등)

**코드 예시**:
```c
FILE *fp = fopen("/mnt/sd/motion_results.txt", "w");
if (fp != NULL) {
    fprintf(fp, "// Motion Estimation Results\n");
    fprintf(fp, "// Format: Block[Y][X] = (MV_X, MV_Y)\n");
    fprintf(fp, "static const uint32_t motion_vectors[%d] = {\n", OUT_BLOCKS);
    for (int i = 0; i < OUT_BLOCKS; i++) {
        fprintf(fp, "    0x%08X,\n", result_buf[i]);
    }
    fprintf(fp, "};\n");
    fclose(fp);
    xil_printf("Results saved to /mnt/sd/motion_results.txt\n");
}
```

**주의사항**:
- 파일 시스템이 마운트되어 있어야 함
- SD 카드나 플래시 메모리 경로 사용
- Vitis에서 파일 I/O 지원 여부 확인 필요

---

## 📈 결과 분석

### Motion Vector 해석

**예시**:
- `Block[5][10] = (3, -2)`: 
  - 현재 프레임의 (5, 10) 블록이
  - 참조 프레임에서 X 방향으로 +3, Y 방향으로 -2만큼 이동

**의미**:
- **양수 MV_X**: 오른쪽으로 이동
- **음수 MV_X**: 왼쪽으로 이동
- **양수 MV_Y**: 아래쪽으로 이동
- **음수 MV_Y**: 위쪽으로 이동

### 통계 분석

**Zero motion vectors 비율**:
- **높은 비율 (70% 이상)**: 정적인 장면 (움직임 적음)
- **낮은 비율 (30% 이하)**: 동적인 장면 (움직임 많음)

**Motion Vector 범위**:
- **작은 범위 (±4 이하)**: 미세한 움직임
- **큰 범위 (±16 이상)**: 큰 움직임

---

## 🔧 출력 코드 위치

**파일**: `vitiscode/motion_vitis_with_txt_data.c`

**함수 위치**: `main()` 함수의 끝부분

**출력 함수**:
- Raw 데이터 출력
- Motion Vector 상세 출력
- Motion Vector 통계 출력

---

## 📋 출력 예시

```
==== Results ====
Block Count = 300

First 10 raw results (hex):
  result_buf[0] = 0x00000000
  result_buf[1] = 0x00010000
  result_buf[2] = 0xFFFF0001
  ...

==== Motion Vectors (Block[Y][X] = (MV_X, MV_Y)) ====
Total blocks: 300 (20x15 blocks)

Block[ 0][ 0] = (   0,    0)  Block[ 0][ 1] = (   1,    0)  Block[ 0][ 2] = (   0,   -1)  Block[ 0][ 3] = (   1,   -1)  Block[ 0][ 4] = (   2,    0)
Block[ 0][ 5] = (   1,    1)  Block[ 0][ 6] = (   0,    1)  Block[ 0][ 7] = (  -1,    0)  Block[ 0][ 8] = (   0,    0)  Block[ 0][ 9] = (   1,    0)
...

==== Motion Vector Statistics ====
MV_X range: [-16, 16]
MV_Y range: [-16, 16]
Zero motion vectors: 150 / 300 (50.0%)

==== Motion Estimation Complete ====
```

---

## ⚠️ 주의사항

1. **Motion Vector 형식**: HLS 구현에 따라 데이터 형식이 다를 수 있음
2. **블록 순서**: 블록은 행 우선 순서로 저장됨 (Y 먼저, X 나중)
3. **Signed 값**: Motion Vector는 signed 값이므로 음수 해석 필요

---

**작성자**: PL 담당

