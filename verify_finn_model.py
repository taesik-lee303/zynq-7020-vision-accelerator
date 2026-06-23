#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
FINN 모델 검증 스크립트
PyTorch 파일과 finn_weights.h를 비교하여 HLS 코드 검증
"""

import sys
import os

base_path = r"DOCS\deeplearning\pytorch,onnx"
pth_path = os.path.join(base_path, "finn_inter_intra_residual.pth")

print("=" * 80)
print("FINN 모델 검증")
print("=" * 80)

# 1. PyTorch 파일 확인
print("\n[1] PyTorch 파일 확인")
print("-" * 80)

try:
    import torch
    
    # State dict 로드
    state_dict = torch.load(pth_path, map_location='cpu')
    print(f"OK: PyTorch 모델 로드 성공: {pth_path}\n")
    
    print("State Dict Keys:")
    conv_weights = {}
    conv_biases = {}
    for key in sorted(state_dict.keys()):
        shape = list(state_dict[key].shape)
        print(f"  - {key}: shape {shape}")
        
        if 'weight' in key and 'conv' in key:
            # conv1.weight, conv2.weight, conv3.weight 추출
            layer_num = key.replace('conv', '').replace('.weight', '')
            conv_weights[layer_num] = shape
        elif 'bias' in key and 'conv' in key:
            layer_num = key.replace('conv', '').replace('.bias', '')
            conv_biases[layer_num] = shape
    
    print("\n컨볼루션 레이어 분석:")
    for layer_num in sorted(conv_weights.keys()):
        weight_shape = conv_weights[layer_num]
        bias_shape = conv_biases.get(layer_num, None)
        
        # PyTorch Conv weight: [out_ch, in_ch, H, W]
        out_ch = weight_shape[0]
        in_ch = weight_shape[1]
        kernel_h = weight_shape[2]
        kernel_w = weight_shape[3]
        
        print(f"  - Conv{layer_num}:")
        print(f"    Weight: {weight_shape} -> Output: {out_ch} channels, Input: {in_ch} channels, Kernel: {kernel_h}x{kernel_w}")
        if bias_shape:
            print(f"    Bias: {bias_shape} -> {bias_shape[0]} values")
    
    pth_info = {
        'conv_weights': conv_weights,
        'conv_biases': conv_biases
    }
    
except ImportError:
    print("ERROR: PyTorch 라이브러리가 설치되지 않았습니다.")
    print("   설치: pip install torch")
    pth_info = None
except Exception as e:
    print(f"ERROR: PyTorch 파일 확인 실패: {e}")
    import traceback
    traceback.print_exc()
    pth_info = None

# 2. finn_weights.h 정보
print("\n[2] finn_weights.h 정보")
print("-" * 80)

finn_weights_info = {
    '1': {'out_ch': 16, 'in_ch': 3, 'kernel': (3, 3)},
    '2': {'out_ch': 16, 'in_ch': 16, 'kernel': (3, 3)},
    '3': {'out_ch': 1, 'in_ch': 16, 'kernel': (3, 3)}
}

print("finn_weights.h 정보:")
for layer_num, info in finn_weights_info.items():
    print(f"  - Conv{layer_num}:")
    print(f"    Output: {info['out_ch']} channels, Input: {info['in_ch']} channels, Kernel: {info['kernel'][0]}x{info['kernel'][1]}")

# 3. PyTorch와 finn_weights.h 비교
if pth_info:
    print("\n[3] PyTorch와 finn_weights.h 비교")
    print("-" * 80)
    
    all_match = True
    for layer_num in sorted(pth_info['conv_weights'].keys()):
        pth_shape = pth_info['conv_weights'][layer_num]
        finn_info = finn_weights_info.get(layer_num, None)
        
        if finn_info:
            pth_out_ch = pth_shape[0]
            pth_in_ch = pth_shape[1]
            pth_kernel = (pth_shape[2], pth_shape[3])
            
            match = (pth_out_ch == finn_info['out_ch'] and 
                    pth_in_ch == finn_info['in_ch'] and
                    pth_kernel == finn_info['kernel'])
            
            status = "OK" if match else "MISMATCH"
            print(f"  - Conv{layer_num}: {status}")
            if match:
                print(f"    PyTorch: {pth_out_ch} filters, {pth_in_ch} in_ch, {pth_kernel[0]}x{pth_kernel[1]} kernel")
                print(f"    finn_weights.h: {finn_info['out_ch']} filters, {finn_info['in_ch']} in_ch, {finn_info['kernel'][0]}x{finn_info['kernel'][1]} kernel")
            else:
                print(f"    PyTorch: {pth_out_ch} filters, {pth_in_ch} in_ch, {pth_kernel[0]}x{pth_kernel[1]} kernel")
                print(f"    finn_weights.h: {finn_info['out_ch']} filters, {finn_info['in_ch']} in_ch, {finn_info['kernel'][0]}x{finn_info['kernel'][1]} kernel")
                all_match = False
        else:
            print(f"  - Conv{layer_num}: finn_weights.h에 정보 없음")
            all_match = False
    
    if all_match:
        print("\n결론: PyTorch와 finn_weights.h가 일치합니다.")
    else:
        print("\n경고: PyTorch와 finn_weights.h가 불일치합니다.")

# 4. HLS 코드 검증
print("\n[4] HLS 코드 검증")
print("-" * 80)

hls_info = {
    'CH_IN': 3,
    'CH_OUT': 1,
    'NUM_FILTERS': 16,  # conv1
    'NUM_FILTERS2': 16,  # conv2
    'NUM_FILTERS3': 1   # conv3
}

print("HLS 코드 정보 (finn_npu.hpp):")
print(f"  - CH_IN: {hls_info['CH_IN']}")
print(f"  - CH_OUT: {hls_info['CH_OUT']}")
print(f"  - NUM_FILTERS (conv1): {hls_info['NUM_FILTERS']}")
print(f"  - NUM_FILTERS2 (conv2): {hls_info['NUM_FILTERS2']}")
print(f"  - NUM_FILTERS3 (conv3): {hls_info['NUM_FILTERS3']}")

# HLS 코드와 비교
if pth_info:
    print("\nPyTorch와 HLS 코드 비교:")
    hls_match = True
    
    # Conv1
    if '1' in pth_info['conv_weights']:
        pth_conv1 = pth_info['conv_weights']['1']
        match_conv1 = (pth_conv1[0] == hls_info['NUM_FILTERS'] and 
                      pth_conv1[1] == hls_info['CH_IN'])
        status = "OK" if match_conv1 else "MISMATCH"
        print(f"  - Conv1: {status}")
        if match_conv1:
            print(f"    PyTorch: {pth_conv1[0]} filters, {pth_conv1[1]} in_ch")
            print(f"    HLS: {hls_info['NUM_FILTERS']} filters, {hls_info['CH_IN']} in_ch")
        else:
            print(f"    PyTorch: {pth_conv1[0]} filters, {pth_conv1[1]} in_ch")
            print(f"    HLS: {hls_info['NUM_FILTERS']} filters, {hls_info['CH_IN']} in_ch")
            hls_match = False
    
    # Conv2
    if '2' in pth_info['conv_weights']:
        pth_conv2 = pth_info['conv_weights']['2']
        match_conv2 = (pth_conv2[0] == hls_info['NUM_FILTERS2'] and
                      pth_conv2[1] == hls_info['NUM_FILTERS'])
        status = "OK" if match_conv2 else "MISMATCH"
        print(f"  - Conv2: {status}")
        if match_conv2:
            print(f"    PyTorch: {pth_conv2[0]} filters, {pth_conv2[1]} in_ch")
            print(f"    HLS: {hls_info['NUM_FILTERS2']} filters, {hls_info['NUM_FILTERS']} in_ch")
        else:
            print(f"    PyTorch: {pth_conv2[0]} filters, {pth_conv2[1]} in_ch")
            print(f"    HLS: {hls_info['NUM_FILTERS2']} filters, {hls_info['NUM_FILTERS']} in_ch")
            hls_match = False
    
    # Conv3
    if '3' in pth_info['conv_weights']:
        pth_conv3 = pth_info['conv_weights']['3']
        match_conv3 = (pth_conv3[0] == hls_info['NUM_FILTERS3'] and
                      pth_conv3[1] == hls_info['NUM_FILTERS2'])
        status = "OK" if match_conv3 else "MISMATCH"
        print(f"  - Conv3: {status}")
        if match_conv3:
            print(f"    PyTorch: {pth_conv3[0]} filters, {pth_conv3[1]} in_ch")
            print(f"    HLS: {hls_info['NUM_FILTERS3']} filters, {hls_info['NUM_FILTERS2']} in_ch")
        else:
            print(f"    PyTorch: {pth_conv3[0]} filters, {pth_conv3[1]} in_ch")
            print(f"    HLS: {hls_info['NUM_FILTERS3']} filters, {hls_info['NUM_FILTERS2']} in_ch")
            hls_match = False
    
    if hls_match:
        print("\n결론: HLS 코드가 PyTorch 모델과 일치합니다.")
    else:
        print("\n경고: HLS 코드가 PyTorch 모델과 불일치합니다. 수정이 필요합니다.")

# 5. 최종 결론
print("\n" + "=" * 80)
print("최종 결론")
print("=" * 80)

if pth_info:
    print("OK: PyTorch 파일 확인 완료")
    print("\n확인 사항:")
    print("  1. PyTorch 모델 구조 확인")
    print("  2. finn_weights.h와 비교")
    print("  3. HLS 코드 검증")
    print("\n다음 단계:")
    print("  - ONNX 모델은 Netron에서 확인 (http://localhost:8080/)")
    print("  - Residual Connection 구조 확인 필요")
else:
    print("ERROR: PyTorch 파일 확인 실패")
    print("  - 라이브러리 설치: pip install torch")

print("\n" + "=" * 80)

