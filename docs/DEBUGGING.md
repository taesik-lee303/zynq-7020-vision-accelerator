# PS/PL 통합 디버깅 기록의 해석

2026-11-29 소스·문서 검토. 기존 성찰저널은 프로젝트 당시의 기록이며, 아래 항목은 재현 전에 바로잡아야 할 설명입니다. 이번 수정은 소스 코드를 바꾸거나 보드 동작을 새로 검증한 결과가 아닙니다.

## DMA 완료와 IP 시작은 고정된 순서 규칙이 아니다

기존 문서의 “반드시 MM2S 전송 완료 후 IP 시작”은 일반적인 AXI4-Stream 실행 규칙으로 사용할 수 없습니다. 수신 IP가 시작 전 `TREADY`를 올리지 않는 구성에서는 송신 완료를 먼저 기다리면 진행이 멈출 수 있습니다. 따라서 코드의 대기 루프를 정답 예제로 그대로 복사하면 안 됩니다.

선택한 설계에서 수신 버퍼 준비, IP 시작, MM2S/S2MM 활성화, 데이터 크기와 `TLAST`를 함께 확인해야 합니다. DMA 전송 완료와 IP 연산 완료도 별도로 확인하며, 대기에는 제한 시간과 오류 상태 기록이 필요합니다. 이 항목은 스트림 흐름 제어에 근거한 검토이며, 특정 보드에서의 교착을 새로 관찰했다는 뜻은 아닙니다. [AMD AXI4-Stream 포트 설명](https://docs.amd.com/r/en-US/pg102-axi-mm2s-mapper/AXI4-Stream-Ports), [AXI DMA MM2S](https://docs.amd.com/r/en-US/pg021_axi_dma/MM2S).

## 제어 프로토콜과 버스 인터페이스를 구분한다

`ap_ctrl_chain`은 블록 실행 제어 프로토콜이고 `s_axilite`는 제어 레지스터 접근 인터페이스입니다. 둘은 단순한 대체 관계가 아니며 함께 사용될 수 있습니다. 최종 HLS pragma, 생성된 드라이버 헤더, 블록 디자인을 일치시켜 확인해야 합니다. [AMD HLS 제어 레지스터 설명](https://docs.amd.com/r/en-US/ug1399-vitis-hls/S_AXILITE-Control-Register-Map).

## 레지스터 오프셋은 해당 IP 빌드로 확인한다

성찰저널에는 `0x14 → 0x18` 수정 이력이 있습니다. 그러나 이 숫자를 현재 저장소의 모든 IP 버전에 적용해서는 안 됩니다. 최종 bitstream/XSA와 짝을 이루는 생성 헤더·레지스터 맵을 확인해야 하며, 합성 성능 보고서만으로 주소가 입증된다고 표현하지 않습니다. [AMD 하드웨어 제어 문서](https://docs.amd.com/r/en-US/ug1399-vitis-hls/Controlling-Hardware).

## 소스에서 확인할 수 있는 처리

[`vitiscode/motion_vitis_gemini.c`](../vitiscode/motion_vitis_gemini.c)와 [`motion_vitis.txt`](../motion_vitis.txt)에 캐시 Flush/Invalidate, IP 제어 및 완료 대기 코드가 있습니다. 코드가 있다는 사실과 최종 보드에서 모든 경로가 통과했다는 사실은 구분합니다. 인터럽트 처리는 현재 확인한 예시의 성과로 기재하지 않습니다.

`TLAST`도 항상 “영상 마지막 픽셀”이라는 뜻은 아닙니다. 선택한 설계의 패킷 단위가 프레임인지 블록인지에 맞춰 DMA 길이와 함께 검증해야 합니다.

## 다음 보드 검증 때 남길 자료

1. Vivado/Vitis 버전, 보드 및 IP/PS 코드 커밋, bitstream/XSA 파일 해시
2. 동일 입력 데이터, 프레임/블록 크기, DMA 방향별 전송 바이트 수
3. 시작 전후 제어·상태 레지스터와 timeout 시점 로그
4. 출력 이미지와 기준 출력 비교, 재실행 횟수 및 실패 조건
5. CPU/FPGA 각각의 측정 범위, 전송·초기화 포함 여부, 클럭과 반복 횟수
