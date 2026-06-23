-- ==============================================================
-- Vitis HLS - High-Level Synthesis from C, C++ and OpenCL v2021.2 (64-bit)
-- Copyright 1986-2021 Xilinx, Inc. All Rights Reserved.
-- ==============================================================
library ieee; 
use ieee.std_logic_1164.all; 
use ieee.std_logic_unsigned.all;

entity finn_npu_top_initialize_weights_conv2_bias_ROM_AUTO_1R is 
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


architecture rtl of finn_npu_top_initialize_weights_conv2_bias_ROM_AUTO_1R is 

signal address0_tmp : std_logic_vector(AddressWidth-1 downto 0); 
type mem_array is array (0 to AddressRange-1) of std_logic_vector (DataWidth-1 downto 0); 
signal mem : mem_array := (
    0 => "00111101100101000111101101001011", 
    1 => "10111100111111111101011101010110", 
    2 => "10111101100110101001110110101110", 
    3 => "00111100110011101010011001111001", 
    4 => "10111101010101001101111111010010", 
    5 => "00111100001001011011100000111001", 
    6 => "00111100101101100011101111100110", 
    7 => "10111101000111110100110110100100", 
    8 => "10111011011110001110001101010010", 
    9 => "10111101100011110100111000100111", 
    10 => "10111100011101111001010111111101", 
    11 => "10111100110110111010101000011110", 
    12 => "10111100110010001111001010111001", 
    13 => "10111100101011000111011110101010", 
    14 => "10111101000010011110100001011101", 
    15 => "10111100010001010001101010000111" );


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

