// ==============================================================
// Vitis HLS - High-Level Synthesis from C, C++ and OpenCL v2021.2 (64-bit)
// Copyright 1986-2021 Xilinx, Inc. All Rights Reserved.
// ==============================================================
`timescale 1 ns / 1 ps
module finn_npu_top_initialize_weights_Pipeline_VITIS_LOOP_69_9_VITIS_LOOP_70_10_VITIS_LOOP_71_11cud (
address0, ce0, q0, reset,clk);

parameter DataWidth = 2;
parameter AddressWidth = 8;
parameter AddressRange = 144;

input[AddressWidth-1:0] address0;
input ce0;
output reg[DataWidth-1:0] q0;
input reset;
input clk;

reg [DataWidth-1:0] ram[0:AddressRange-1];

initial begin
    $readmemh("./finn_npu_top_initialize_weights_Pipeline_VITIS_LOOP_69_9_VITIS_LOOP_70_10_VITIS_LOOP_71_11cud.dat", ram);
end



always @(posedge clk)  
begin 
    if (ce0) 
    begin
        q0 <= ram[address0];
    end
end



endmodule

