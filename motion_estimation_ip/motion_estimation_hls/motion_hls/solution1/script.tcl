############################################################
## This file is generated automatically by Vitis HLS.
## Please DO NOT edit it.
## Copyright 1986-2021 Xilinx, Inc. All Rights Reserved.
############################################################
open_project motion_hls
set_top motion_estimation_top
add_files motion_estimation.cpp
add_files motion_estimation.hpp
add_files -tb motion_estimation_tb.cpp -cflags "-Wno-unknown-pragmas" -csimflags "-Wno-unknown-pragmas"
open_solution "solution1" -flow_target vivado
set_part {xc7z020-clg484-1}
create_clock -period 10 -name default
config_export -format ip_catalog -output C:/embedded_team_project/motion_estimation_ip -rtl verilog
source "./motion_hls/solution1/directives.tcl"
csim_design
csynth_design
cosim_design -O
export_design -rtl verilog -format ip_catalog -output C:/embedded_team_project/motion_estimation_ip
