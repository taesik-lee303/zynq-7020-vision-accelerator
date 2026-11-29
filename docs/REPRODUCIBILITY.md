# 보드 재현 준비

## 공개 자료 위치

- Vivado 프로젝트: [`motion_estimation_ip/motion_estimation_ip.xpr`](../motion_estimation_ip/motion_estimation_ip.xpr)
- 블록 디자인: [`design_1.bd`](../motion_estimation_ip/motion_estimation_ip.srcs/sources_1/bd/design_1/design_1.bd)
- HLS 소스/테스트벤치: [`motion_estimation_hls`](../motion_estimation_ip/motion_estimation_hls/), [`finn_npu_hls`](../motion_estimation_ip/finn_npu_hls/)
- PS 코드 후보: [`vitiscode`](../vitiscode/), [`motion_vitis.txt`](../motion_vitis.txt), [`제출폴더/vitis`](../제출폴더/vitis/)
- 과거 결과 이미지: [`vitiscode/result.png`](../vitiscode/result.png)

## 실행 전 확정할 조합

현재 저장소에는 개발 중간 코드와 생성 산출물이 함께 있습니다. 최종 성공 실행의 **툴 버전 + 보드 + IP + bitstream/XSA + PS 코드 + 입력 데이터** 조합은 아직 하나의 manifest로 묶이지 않았습니다. 따라서 임의의 `.c` 파일과 IP를 조합해 재현 가능하다고 안내하지 않습니다.

1. 당시 사용한 프로젝트를 열어 IP 경로·버전과 대상 디바이스를 확인합니다.
2. 클럭·리셋·주소 맵 및 DMA 연결을 검토하고 하드웨어 산출물과 PS 플랫폼을 일치시킵니다.
3. 생성 드라이버 헤더와 PS의 레지스터 오프셋을 대조합니다.
4. 단일 연산 경로부터 시작해 버퍼 크기, 완료 신호, timeout 및 출력 데이터를 확인합니다.
5. 통합 실행 결과와 파일 해시를 함께 보관한 뒤 재현 명령을 추가합니다.

2026-11-29에는 문서와 소스 경로를 검토했습니다. Vivado/Vitis 합성·구현·보드 실행은 수행하지 않았습니다. 실행 결과가 없는 합성 성능 수치를 전체 시스템 성능으로 환산하지 않습니다.
