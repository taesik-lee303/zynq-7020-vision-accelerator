# [페이지 제목]
[프로젝트 2] Zynq-7020 기반 실시간 영상처리 H/W-S/W 통합 검증

<br>

<table style="width:100%; border:none;">
<tr style="border:none; vertical-align:top;">

<!-- 왼쪽 영역 -->
<td style="width:45%; padding: 20px; border-right: 2px solid #eaecef;">
<h3 style="color:#E0163D; margin-top:0;">📋 SK하이닉스 필수 기재 항목</h3>

**▪ 연구 주제**
> ARM 프로세서와 FPGA 연동을 통한 하드웨어 가속 시스템 설계 (Motion Estimation & FINN NPU)

**▪ 연구 목적**
> AXI4-Lite 인터페이스 아키텍처 최적화 및 시스템 레벨 통신 병목 해결

**▪ 나의 역할**
> - H/W 아키텍처 설계 (HLS를 통한 IP 모듈화)
> - 레지스터 맵 오프셋 주소 분석 (`csynth.xml` 기반 분석)
> - 캐시 동기화 로직 디버깅 (`Xil_DCacheFlushRange` 및 Invalidate 적용)

**▪ 주요 성과**
> - **치명적 타임아웃 오류 완벽 해결**: DMA MM2S 대기 로직 및 레지스터 오프셋 수정으로 안정성 확보
> - **최고 학점 A+ 취득**
> - **25,750배 속도 향상 달성**: ARM 코어 단독 대비 압도적인 하드웨어 가속 성능 입증

</td>

<!-- 오른쪽 영역 -->
<td style="width:55%; padding: 20px;">
<h3 style="color:#0055A4; margin-top:0;">📊 증빙 자료 (문제 해결 도식화)</h3>

#### 💡 Troubleshooting Process (H/W-S/W 통신 병목 및 오동작 해결)

문제가 발생했을 때 단순 코드 수정에 그치지 않고, 시스템 레벨에서 원인을 추적하여 본질적인 통신 오류를 해결했습니다.

```mermaid
flowchart TD
    A([🚨 1. 에러 발생]):::error --> B[🔍 2. 패킷 및 상태 분석]:::analyze
    B --> C[⚙️ 3. 레지스터 오프셋 수정]:::fix
    C --> D[🔄 4. Cache 동기화]:::sync
    D --> E([🚀 5. 수율 및 속도 극대화]):::success

    %% 단계별 상세 내용
    A_desc["- DMA 전송 전 IP 시작으로 인한 오동작<br>- 지속적인 FINN NPU 타임아웃 발생"]
    B_desc["- UART 디버그 로그로 DMA SR / AP_CTRL 확인<br>- S2MM 완료, MM2S 미완료 상태 파악"]
    C_desc["- csynth.xml 문서 분석 수행<br>- block_count 오프셋 수정 (0x14 ➔ 0x18)"]
    D_desc["- Xil_DCacheFlushRange 적용<br>- Xil_DCacheInvalidateRange 적용"]
    E_desc["- 시스템 안정성 100% 달성<br>- ARM 대비 25,750배 가속 성능 증명"]

    A -.-> A_desc:::detail
    B -.-> B_desc:::detail
    C -.-> C_desc:::detail
    D -.-> D_desc:::detail
    E -.-> E_desc:::detail

    %% 스타일 정의
    classDef error fill:#ffe5e5,stroke:#ff4d4f,stroke-width:2px,color:#cf1322,font-weight:bold
    classDef analyze fill:#e6f7ff,stroke:#1890ff,stroke-width:2px,color:#096dd9,font-weight:bold
    classDef fix fill:#fff0f6,stroke:#eb2f96,stroke-width:2px,color:#c41d7f,font-weight:bold
    classDef sync fill:#f6ffed,stroke:#52c41a,stroke-width:2px,color:#389e0d,font-weight:bold
    classDef success fill:#fffbe6,stroke:#faad14,stroke-width:2px,color:#d46b08,font-weight:bold
    classDef detail fill:#fafafa,stroke:#d9d9d9,stroke-width:1px,color:#595959,text-align:left,font-size:13px
```

</td>
</tr>
</table>

<br>

> [!TIP]
> **디자인 팁 적용**: SK하이닉스의 인재상이나 지원 직무(설계/검증)에 맞춰 **'문서(csynth.xml) 분석 능력'**과 **'시스템 레벨(Cache, DMA, IP)의 통합 디버깅 역량'**이 돋보이도록 도식화에 구체적인 키워드(`0x14 ➔ 0x18`, `Xil_DCacheFlushRange`)를 포함하여 작성했습니다.
