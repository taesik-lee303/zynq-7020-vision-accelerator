// ==============================================================
// Vitis HLS - High-Level Synthesis from C, C++ and OpenCL v2021.2 (64-bit)
// Copyright 1986-2021 Xilinx, Inc. All Rights Reserved.
// ==============================================================
`timescale 1 ns / 1 ps
module finn_npu_top_initialize_weights_Pipeline_VITIS_LOOP_54_6_VITIS_LOOP_55_7_VITIS_LOOP_56_8_cbkb (
address0, ce0, q0, reset,clk);

parameter DataWidth = 2;
parameter AddressWidth = 12;
parameter AddressRange = 2304;

input[AddressWidth-1:0] address0;
input ce0;
output reg[DataWidth-1:0] q0;
input reset;
input clk;

reg [DataWidth-1:0] ram[0:AddressRange-1];

initial begin
    $readmemh("./finn_npu_top_initialize_weights_Pipeline_VITIS_LOOP_54_6_VITIS_LOOP_55_7_VITIS_LOOP_56_8_cbkb.dat", ram);
end



always @(posedge clk)  
begin 
    if (ce0) 
    begin
        q0 <= ram[address0];
    end
end



endmodule

