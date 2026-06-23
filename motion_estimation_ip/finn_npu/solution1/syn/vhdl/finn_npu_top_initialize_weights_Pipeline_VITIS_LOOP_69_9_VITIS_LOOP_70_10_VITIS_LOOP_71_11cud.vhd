-- ==============================================================
-- Vitis HLS - High-Level Synthesis from C, C++ and OpenCL v2021.2 (64-bit)
-- Copyright 1986-2021 Xilinx, Inc. All Rights Reserved.
-- ==============================================================
library ieee; 
use ieee.std_logic_1164.all; 
use ieee.std_logic_unsigned.all;

entity finn_npu_top_initialize_weights_Pipeline_VITIS_LOOP_69_9_VITIS_LOOP_70_10_VITIS_LOOP_71_11cud is 
    generic(
             DataWidth     : integer := 2; 
             AddressWidth     : integer := 8; 
             AddressRange    : integer := 144
    ); 
    port (
          address0      : in std_logic_vector(AddressWidth-1 downto 0); 
          ce0       : in std_logic; 
          q0         : out std_logic_vector(DataWidth-1 downto 0);
          reset     : in std_logic;
          clk       : in std_logic
    ); 
end entity; 


architecture rtl of finn_npu_top_initialize_weights_Pipeline_VITIS_LOOP_69_9_VITIS_LOOP_70_10_VITIS_LOOP_71_11cud is 

signal address0_tmp : std_logic_vector(AddressWidth-1 downto 0); 
type mem_array is array (0 to AddressRange-1) of std_logic_vector (DataWidth-1 downto 0); 
signal mem : mem_array := (
    0 => "01", 1 => "11", 2 to 3=> "00", 4 to 8=> "01", 9 => "11", 10 to 11=> "01", 
    12 to 15=> "11", 16 => "01", 17 to 18=> "11", 19 => "00", 20 => "11", 21 => "00", 
    22 => "01", 23 => "11", 24 => "01", 25 => "00", 26 to 29=> "11", 30 to 31=> "00", 
    32 => "11", 33 => "00", 34 to 37=> "01", 38 => "00", 39 to 41=> "11", 42 to 46=> "00", 
    47 => "01", 48 => "11", 49 to 51=> "01", 52 => "00", 53 => "01", 54 => "11", 
    55 to 56=> "01", 57 to 58=> "00", 59 => "11", 60 => "00", 61 to 62=> "11", 63 => "01", 
    64 => "00", 65 => "11", 66 => "00", 67 => "11", 68 => "00", 69 => "01", 
    70 => "00", 71 => "01", 72 to 73=> "00", 74 => "01", 75 => "11", 76 => "01", 
    77 to 78=> "00", 79 => "01", 80 to 81=> "11", 82 => "00", 83 => "11", 84 => "00", 
    85 => "01", 86 to 87=> "00", 88 => "01", 89 => "00", 90 to 92=> "11", 93 => "01", 
    94 => "00", 95 => "11", 96 to 97=> "01", 98 => "11", 99 to 100=> "01", 101 to 104=> "00", 
    105 to 108=> "11", 109 to 110=> "01", 111 => "11", 112 => "00", 113 to 115=> "01", 116 => "00", 
    117 to 119=> "01", 120 to 121=> "00", 122 => "11", 123 to 124=> "00", 125 => "11", 126 => "00", 
    127 => "11", 128 to 129=> "01", 130 => "00", 131 => "01", 132 to 135=> "00", 136 to 137=> "01", 
    138 => "11", 139 to 140=> "00", 141 => "01", 142 => "00", 143 => "11" );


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

