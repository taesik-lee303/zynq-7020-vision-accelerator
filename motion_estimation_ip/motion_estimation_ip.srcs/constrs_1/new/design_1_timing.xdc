################################################################################
# Motion Estimation IP Clock Constraint (140MHz)
################################################################################
# clk_out1 = 140MHz = 7.143ns period
# Clocking Wizard 출력 클럭 제약
create_clock -period 7.143 -name clk_out1_140mhz [get_nets -hierarchical -filter {NAME =~ "*clk_wiz_0*clk_out1"}]

# Motion Estimation IP ap_clk 제약 (Generated Clock)
# ap_clk은 clk_out1과 동일하므로 같은 제약 사용
create_generated_clock -name motion_estimation_ap_clk \
    -source [get_pins -hierarchical -filter {NAME =~ "*clk_wiz_0*clk_out1"}] \
    -divide_by 1 \
    [get_pins -hierarchical -filter {NAME =~ "*motion_estimation_top_0*ap_clk"}]

################################################################################
# FINN NPU IP Clock Constraint (110MHz)
################################################################################
# clk_out2 = 110MHz = 9.091ns period
# Clocking Wizard 출력 클럭 제약
create_clock -period 9.091 -name clk_out2_110mhz [get_nets -hierarchical -filter {NAME =~ "*clk_wiz_0*clk_out2"}]

# FINN NPU IP ap_clk 제약 (Generated Clock)
# ap_clk은 clk_out2와 동일하므로 같은 제약 사용
create_generated_clock -name finn_npu_ap_clk \
    -source [get_pins -hierarchical -filter {NAME =~ "*clk_wiz_0*clk_out2"}] \
    -divide_by 1 \
    [get_pins -hierarchical -filter {NAME =~ "*finn_npu_top_0*ap_clk"}]

################################################################################
# Clock Groups (비동기 클럭 그룹)
################################################################################
# 서로 다른 클럭 도메인은 비동기로 설정
set_clock_groups -asynchronous \
    -group [get_clocks clk_out1_140mhz] \
    -group [get_clocks clk_out2_110mhz] \
    -group [get_clocks -of_objects [get_pins -hierarchical -filter {NAME =~ "*processing_system7_0*FCLK_CLK0"}]]

################################################################################
# False Paths (리셋 신호)
################################################################################
# 리셋 신호는 False Path로 설정 (타이밍 분석 제외)
set_false_path -from [get_pins -hierarchical -filter {NAME =~ "*proc_sys_reset*ext_reset_in"}] -to [all_registers]

################################################################################
# Multicycle Paths (필요 시 추가)
################################################################################
# 특정 경로에 Multicycle 설정이 필요한 경우 여기에 추가
# 예: set_multicycle_path -setup 2 -from [get_clocks clk_out1_140mhz] -to [get_clocks clk_out2_110mhz]

