<project xmlns="com.autoesl.autopilot.project" name="finn_npu" top="finn_npu_top">
    <includePaths/>
    <libraryPaths/>
    <Simulation>
        <SimFlow name="csim" csimMode="0" lastCsimMode="0"/>
    </Simulation>
    <files xmlns="">
        <file name="../../finn_npu_hls/finn_npu_tb.cpp" sc="0" tb="1" cflags=" -Wno-unknown-pragmas" csimflags=" -Wno-unknown-pragmas" blackbox="false"/>
        <file name="finn_npu_hls/finn_npu.cpp" sc="0" tb="false" cflags="" csimflags="" blackbox="false"/>
        <file name="finn_npu_hls/finn_npu.hpp" sc="0" tb="false" cflags="" csimflags="" blackbox="false"/>
        <file name="finn_npu_hls/finn_weights.h" sc="0" tb="false" cflags="" csimflags="" blackbox="false"/>
    </files>
    <solutions xmlns="">
        <solution name="solution1" status="active"/>
    </solutions>
</project>

