-- ==============================================================
-- Vitis HLS - High-Level Synthesis from C, C++ and OpenCL v2021.2 (64-bit)
-- Copyright 1986-2021 Xilinx, Inc. All Rights Reserved.
-- ==============================================================
library ieee; 
use ieee.std_logic_1164.all; 
use ieee.std_logic_unsigned.all;

entity finn_npu_top_initialize_weights_Pipeline_VITIS_LOOP_36_1_conv1_bias_ROM_AUTO_1R is 
    generic(
             DataWidth     : integer := 32; 
             AddressWidth     : integer := 4; 
             AddressRange    : integer := 16
    ); 
    port (
          address0      : in std_logic_vector(AddressWidth-1 downto 0); 
          ce0       : in std_logic; 
          q0         : out std_logic_vector(DataWidth-1 downto 0);
          reset     : in std_logic;
          clk       : in std_logic
    ); 
end entity; 


architecture rtl of finn_npu_top_initialize_weights_Pipeline_VITIS_LOOP_36_1_conv1_bias_ROM_AUTO_1R is 

signal address0_tmp : std_logic_vector(AddressWidth-1 downto 0); 
type mem_array is array (0 to AddressRange-1) of std_logic_vector (DataWidth-1 downto 0); 
signal mem : mem_array := (
    0 => "10111101100111011100010001111101", 
    1 => "00111101101100010000110110000111", 
    2 => "10111110000100000110010101111000", 
    3 => "00111101100001111011110001101110", 
    4 => "00111100110011000100010011011011", 
    5 => "00111101011110001010011111100101", 
    6 => "10111101110101001101010100000011", 
    7 => "00111101000111011111011110100101", 
    8 => "00111101100101100011001100111111", 
    9 => "10111101110000000000100110001101", 
    10 => "00111101001001000011000110110000", 
    11 => "00111110000000101100001010011010", 
    12 => "00111101001100011101011000110001", 
    13 => "10111101110100010011000011001001", 
    14 => "10111101000010000000010111111100", 
    15 => "00111110000110110011000101001000" );


begin 


memory_access_guard_0: process (address0) 
begin
      address0_tmp <= address0;
--synthesis translate_off
      if (CONV_INTEGER(address0) > AddressRange-1) then
           address0_tmp <= (others => '0');
      else 
           address0_tmp <= address0;
      end if;
--synthesis translate_on
end process;

p_rom_access: process (clk)  
begin 
    if (clk'event and clk = '1') then
        if (ce0 = '1') then 
            q0 <= mem(CONV_INTEGER(address0_tmp)); 
        end if;
    end if;
end process;

end rtl;

