# Zynq-7020 영상 복원 가속기 — PS/PL 통합 프로젝트

**ARM 프로세서와 FPGA 사이의 데이터 경로를 구성하고, 연산 IP·DMA·제어 소프트웨어를 연결한 임베디드 시스템 팀 프로젝트입니다.** Motion Estimation과 신경망 기반 복원 IP를 활용해 영상 처리 가속을 목표로 했습니다.

## 담당 역할과 구현 범위

이태식의 중심 역할은 **PL 블록 디자인 구성, HLS 기반 IP 연동, PS/PL 데이터 경로 통합 및 디버깅**입니다. CNN 학습 및 PS 소프트웨어 담당 팀원과 협업했으며, 모델 학습부터 전체 시스템까지 개인 단독 개발한 프로젝트는 아닙니다.

- C/C++ 기반 HLS IP와 Zynq PS를 연결하고 클럭·리셋·주소·AXI 연결을 점검
- UART 로그와 DMA/IP 상태를 비교해 전송 정지와 데이터 경로 문제를 분석
- PS가 사용하는 버퍼와 DMA 전송 사이의 캐시 처리 및 데이터 크기 확인
- 연산 결과 이미지와 설계·성찰 기록 정리

HLS IP 통합 경험과 직접 RTL을 작성한 경험은 구분합니다. 아래 코드는 여러 개발 단계의 자료를 포함하며, 하나의 최종 배포 버전으로 정리된 패키지는 아닙니다.

## 시스템 구성

```text
PS(ARM): 입력 준비·제어 레지스터 설정·결과 확인
       │ 메모리/버퍼 ↔ AXI DMA ↔ AXI4-Stream
PL(FPGA): Motion Estimation / 신경망 복원 연산 IP
       └ 제어 경로: AXI4-Lite, 데이터 경로: DMA 및 스트림
```

프로젝트의 단계별 처리 개요입니다. IP 사이의 직접 스트림 연결 여부와 PS를 거치는 전처리/후처리는 선택한 블록 디자인 및 PS 코드에 따라 확인해야 합니다.

## 먼저 볼 자료

| 자료 | 확인할 내용 |
|---|---|
| [Vivado 블록 디자인](motion_estimation_ip/motion_estimation_ip.srcs/sources_1/bd/design_1/design_1.bd) | PS·DMA·IP 연결 구성 |
| [Motion Estimation HLS](motion_estimation_ip/motion_estimation_hls/) | 연산 소스와 합성 자료 |
| [신경망 HLS 소스](motion_estimation_ip/finn_npu_hls/) · [합성 자료](motion_estimation_ip/finn_npu/) | 신경망 복원 IP 구현과 보고서 |
| [PS 통합 코드](vitiscode/motion_vitis_gemini.c) · [다른 제어 코드](motion_vitis.txt) | 버퍼, 캐시, 레지스터, 폴링 흐름. 개발 단계별 차이 있음 |
| [ONNX 구조 분석](parse_onnx_structure.py) · [분석 스크립트](analyze_onnx.py) | 모델 구조·파라미터 확인 |
| [디버깅 검토](docs/DEBUGGING.md) | DMA 순서, 제어 프로토콜, 레지스터 해석의 주의점 |
| [재현 준비](docs/REPRODUCIBILITY.md) | 보드 재실행에 필요한 버전·산출물과 미확인 항목 |
| [성찰저널](PBL_성찰저널.md) | 프로젝트 과정과 정정 사항 |

## 결과 자료와 성능 해석

![저장소에 보관된 영상 처리 결과](vitiscode/result.png)

기존 결과 이미지입니다. 2026-11-29 문서 정리 과정에서 새로 측정한 결과는 아닙니다.

- 현재 공개 자료만으로는 CPU와 FPGA의 동일 입력·동일 연산 범위·전송 포함 여부를 맞춘 성능 비교를 확정하기 어렵습니다.
- 기존의 **25,750배 가속, 에러율 0%, 안정성 100%** 표현은 검증 가능한 비교 조건과 반복 시험 로그가 연결되지 않아 성과 지표에서 제외했습니다.
- 실시간 처리는 프로젝트 목표입니다. 전체 파이프라인의 지속 FPS·지연 시간을 이번 정리에서 입증한 것은 아닙니다.
- 공개 PS 예시의 완료 확인은 폴링 방식입니다. 인터럽트 기반 처리 완료를 구현 성과로 표시하지 않습니다.

## 재현 상태

```bash
git clone https://github.com/taesik-lee303/zynq-7020-vision-accelerator.git
cd zynq-7020-vision-accelerator
```

소스 열람 이후에는 Vivado/Vitis, 보드, 해당 IP 버전과 일치하는 하드웨어 플랫폼이 필요합니다. 실제 보드와 툴체인을 사용한 재빌드는 이번 문서 정리 범위에 포함되지 않습니다. [재현 준비 문서](docs/REPRODUCIBILITY.md)에 확인 순서를 정리했습니다.
