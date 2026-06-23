# 🚀 Zynq-7020 기반 실시간 영상처리 H/W-S/W 통합 가속 시스템

![Xilinx Zynq](https://img.shields.io/badge/Xilinx-Zynq--7020-blue)
![C/C++](https://img.shields.io/badge/Language-C%2FC%2B%2B-00599C)
![Python](https://img.shields.io/badge/Python-3.x-3776AB)
![Vitis](https://img.shields.io/badge/Tool-Vitis_HLS-brightgreen)
![Vivado](https://img.shields.io/badge/Tool-Vivado-orange)

> **"ARM 프로세서와 FPGA 연동을 통한 하드웨어 가속 시스템 설계 및 통합 검증"**

이 프로젝트는 Xilinx Zynq-7020 보드를 활용하여 **Motion Estimation(움직임 예측)** 및 **FINN NPU(신경망 가속기)** IP를 HLS로 설계하고, ARM 프로세서와 FPGA(PL) 간의 시스템 레벨 통합(Co-design)을 구현한 결과물입니다.

---

## 🎯 프로젝트 요약

- **목표**: 대용량 영상 데이터의 실시간 처리를 위한 H/W 가속기 설계 및 S/W 연동
- **핵심 역할**: H/W 아키텍처 설계, AXI4-Lite 기반 레지스터 맵 설계, Cache/DMA 병목 현상 디버깅
- **주요 성과**:
  - 시스템 레벨 통신 오류(FINN NPU 타임아웃) 분석 및 완벽 해결
  - ARM 코어 단독 구동 대비 **25,750배 속도 향상** 달성 (수율 극대화)
  - 최고 학점 (A+) 취득

---

## 📂 주요 파일 및 디렉토리 구조 (Key Repository Components)

프로젝트에 포함된 수많은 파일 중, 핵심적인 아키텍처 설계와 문제 해결 과정을 보여주는 주요 소스코드는 다음과 같습니다.

### 1. H/W & S/W 통합 디버깅 (Troubleshooting)
- 📝 **[`PBL_성찰저널.md`](./PBL_성찰저널.md)**
  - 이 프로젝트의 가장 핵심적인 **디버깅 기록 및 문제 해결 리포트**입니다.
  - AXI4-Lite 인터페이스 최적화, DMA MM2S 대기 로직 개발, `0x14 ➔ 0x18` 레지스터 오프셋 수정(`csynth.xml` 분석), 그리고 `Xil_DCacheFlushRange`를 통한 캐시 동기화 과정 등 시스템 검증(Verification) 전 과정이 상세히 기록되어 있습니다.

### 2. ARM 프로세서 (PS) 제어 로직
- 💻 **[`vitiscode/motion_vitis_gemini.c`](./vitiscode/)** (및 `motion_vitis.txt`)
  - ARM Cortex-A9에서 동작하는 Vitis S/W 코드입니다.
  - HLS로 합성된 IP(Motion Estimation, FINN NPU)들을 제어하며, DMA를 활용해 FPGA 메모리와 고속 통신을 수행합니다.
  - **주요 기술**: DMA Interrupt 핸들링, Cache Coherency 유지 (Invalidate / Flush), IP 제어 레지스터 매핑.

### 3. NPU 모델 아키텍처 분석 스크립트
- 🐍 **[`analyze_onnx.py`](./analyze_onnx.py) / [`parse_onnx_structure.py`](./parse_onnx_structure.py)**
  - FINN NPU를 HLS로 합성하기 전, ONNX 모델(`finn_residual_refine.onnx`)의 구조를 분석하는 Python 자동화 스크립트입니다.
  - **기능**: 모델의 가중치, 커널 셰이프(Kernel Shape), 잔차 연결(Residual Connection) 여부를 파악하여 HLS C++ 코드 작성을 위한 파라미터를 동적으로 추출합니다.

### 4. 하드웨어 IP 자원
- 📦 **[`finn_hls_real/`](./finn_hls_real/) & [`motion_estimation_ip/`](./motion_estimation_ip/)**
  - C/C++ 기반 HLS(High-Level Synthesis)를 거쳐 합성된 하드웨어 IP와 Vivado Block Design에 사용되는 `.xpr.zip` 패키지들이 저장되어 있습니다.

### 5. 프레젠테이션 자료 (포트폴리오 제출용)
- 📊 **[`제출폴더/SKHynix_PPT_Draft.md`](./제출폴더/SKHynix_PPT_Draft.md)**
  - SK하이닉스 등 기업 제출을 위해 프로젝트의 성과와 트러블슈팅 과정을 도식화(`Mermaid`)하여 압축한 프레젠테이션 초안입니다.

---

## 🛠 핵심 트러블슈팅 및 해결 과정 (Troubleshooting)

단순한 모듈 통합에 그치지 않고, 시스템 엔지니어의 관점에서 **통신 병목 및 오동작**을 분석하고 해결했습니다.

1. **에러 발생**: DMA 전송 완료 전 IP 구동으로 인한 동기화 실패 및 지속적인 FINN NPU 타임아웃 오류.
2. **상태 분석**: UART 디버그 로그를 통한 DMA SR(Status Register) 및 AP_CTRL 모니터링 수행.
3. **설계 문서 기반 분석**: HLS 합성 결과물인 `csynth.xml` 문서를 역추적하여, `block_count` 레지스터 오프셋이 `0x14`가 아닌 `0x18`임을 파악 및 수정.
4. **Cache 동기화**: PS 캐시와 PL 메모리 간 불일치(Data Incoherency)를 해결하기 위해 DMA 전송 전후로 `Xil_DCacheFlushRange`, `Xil_DCacheInvalidateRange` 적용.
5. **결과**: **에러율 0%** 달성 및 ARM 프로세서 단독 대비 가속 성능 극대화 입증.

---

## 👨‍💻 역량 요약 (Competencies)

- **System-level Debugging**: FPGA PL과 ARM PS 간의 AXI 통신 오류, 캐시 불일치, DMA 타이밍 이슈 등 복합적인 하드웨어-소프트웨어 에러 상황에 대한 역추적 및 원인 규명 능력을 보유하고 있습니다.
- **Documentation & Analysis**: `csynth.xml` 및 ONNX 모델 데이터 등 파생되는 저수준(Low-level) 문서를 분석하여 정확한 하드웨어 스펙을 코드로 반영합니다.
- **Hardware/Software Co-design**: Xilinx Vitis와 Vivado를 활용해 알고리즘을 하드웨어로 분리하고, 전체 통신 파이프라인을 조율하는 데 익숙합니다.
