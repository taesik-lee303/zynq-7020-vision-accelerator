# FINN NPU HLS Directives
# 전역 변수 최적화 설정

# 주의: 전역 변수는 함수 내부에서 사용될 때 최적화 적용
# conv2d_layer 함수에서 weights1_global 사용 시 최적화
set_directive_array_partition -type cyclic -factor 4 -dim 1 conv2d_layer weights1_global
set_directive_array_partition -type complete conv2d_layer bias1_global

# conv2d_layer2 함수에서 weights2_global 사용 시 최적화
set_directive_array_partition -type complete -dim 1 conv2d_layer2 weights2_global
set_directive_array_partition -type complete conv2d_layer2 bias2_global

# 파이프라인 최적화는 코드 내부 #pragma로 처리됨

