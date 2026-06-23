############################################################
## This file is generated automatically by Vitis HLS.
## Please DO NOT edit it.
## Copyright 1986-2021 Xilinx, Inc. All Rights Reserved.
############################################################
open_project finn_npu
set_top finn_npu_top
add_files finn_npu_hls/finn_weights.h
add_files finn_npu_hls/finn_npu.hpp
add_files finn_npu_hls/finn_npu.cpp
add_files -tb finn_npu_hls/finn_npu_tb.cpp -cflags "-Wno-unknown-pragmas" -csimflags "-Wno-unknown-pragmas"
open_solution "solution1" -flow_target vivado
set_part {xc7z020-clg484-1}
create_clock -period 10 -name default
config_export -format ip_catalog -output C:/embedded_team_project/motion_estimation_ip/finn_npu_hls -rtl verilog
source "./finn_npu/solution1/directives.tcl"
csim_design
csynth_design
cosim_design -O
export_design -rtl verilog -format ip_catalog -output C:/embedded_team_project/motion_estimation_ip/finn_npu_hls
