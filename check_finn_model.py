#!/usr/bin/env python3
"""
FINN 모델 구조 확인 스크립트
ONNX와 PyTorch 파일을 확인하여 HLS 코드와 일치하는지 검증
"""

import sys
import os
import numpy as np

# 경로 설정
base_path = "DOCS/deeplearning/pytorch,onnx"
onnx_path = os.path.join(base_path, "finn_residual_refine.onnx")
pth_path = os.path.join(base_path, "finn_inter_intra_residual.pth")

print("=" * 80)
print("FINN 모델 구조 확인")
print("=" * 80)

# 1. ONNX 파일 확인
print("\n[1] ONNX 파일 확인")
print("-" * 80)

try:
    import onnx
    import onnxruntime as ort
    
    # ONNX 모델 로드
    model = onnx.load(onnx_path)
    onnx.checker.check_model(model)
    print(f"✅ ONNX 모델 로드 성공: {onnx_path}")
    
    # 입력/출력 정보
    print("\n📥 입력 정보:")
    for input_tensor in model.graph.input:
        shape = [dim.dim_value if dim.dim_value > 0 else '?' 
                 for dim in input_tensor.type.tensor_type.shape.dim]
        print(f"  - Name: {input_tensor.name}")
        print(f"  - Shape: {shape}")
        print(f"  - Type: {input_tensor.type.tensor_type.elem_type}")
    
    print("\n📤 출력 정보:")
    for output_tensor in model.graph.output:
        shape = [dim.dim_value if dim.dim_value > 0 else '?' 
                 for dim in output_tensor.type.tensor_type.shape.dim]
        print(f"  - Name: {output_tensor.name}")
        print(f"  - Shape: {shape}")
        print(f"  - Type: {output_tensor.type.tensor_type.elem_type}")
    
    # 레이어 구조 확인
    print("\n🏗️ 레이어 구조:")
    conv_layers = []
    add_nodes = []
    for node in model.graph.node:
        if node.op_type == 'Conv':
            # Weight 찾기
            weight_name = None
            for inp in node.input:
                if 'weight' in inp.lower() or 'conv' in inp.lower():
                    weight_name = inp
                    break
            
            # 입력/출력 확인
            print(f"  - {node.name}: {node.op_type}")
            print(f"    Inputs: {node.input}")
            print(f"    Outputs: {node.output}")
            conv_layers.append({
                'name': node.name,
                'inputs': node.input,
                'outputs': node.output
            })
        elif node.op_type == 'Add':
            print(f"  - {node.name}: {node.op_type} (Residual Connection)")
            print(f"    Inputs: {node.input}")
            print(f"    Outputs: {node.output}")
            add_nodes.append({
                'name': node.name,
                'inputs': node.input,
                'outputs': node.output
            })
    
    # 초기화 데이터 확인 (가중치)
    print("\n⚖️ 가중치 정보:")
    for initializer in model.graph.initializer:
        if 'weight' in initializer.name.lower() or 'conv' in initializer.name.lower():
            shape = list(initializer.dims)
            print(f"  - {initializer.name}: shape {shape}")
            if len(shape) == 4:  # Conv weight: [out_ch, in_ch, H, W]
                print(f"    → Output channels: {shape[0]}, Input channels: {shape[1]}")
    
    # ONNX Runtime으로 테스트
    print("\n🧪 ONNX Runtime 테스트:")
    session = ort.InferenceSession(onnx_path)
    input_name = session.get_inputs()[0].name
    input_shape = session.get_inputs()[0].shape
    output_shape = session.get_outputs()[0].shape
    
    print(f"  - Input name: {input_name}")
    print(f"  - Input shape: {input_shape}")
    print(f"  - Output shape: {output_shape}")
    
    # 테스트 입력 생성
    if input_shape[0] == 'batch' or input_shape[0] == 1:
        test_input = np.random.randint(-128, 128, (1, input_shape[1], input_shape[2], input_shape[3]), dtype=np.int8)
    else:
        test_input = np.random.randint(-128, 128, tuple(input_shape), dtype=np.int8)
    
    outputs = session.run(None, {input_name: test_input})
    print(f"  - Test input shape: {test_input.shape}")
    print(f"  - Test output shape: {outputs[0].shape}")
    print(f"  - Test input range: [{test_input.min()}, {test_input.max()}]")
    print(f"  - Test output range: [{outputs[0].min()}, {outputs[0].max()}]")
    
    onnx_info = {
        'input_shape': input_shape,
        'output_shape': output_shape,
        'conv_layers': conv_layers,
        'add_nodes': add_nodes
    }
    
except ImportError:
    print("❌ ONNX 라이브러리가 설치되지 않았습니다.")
    print("   설치: pip install onnx onnxruntime")
    onnx_info = None
except Exception as e:
    print(f"❌ ONNX 파일 확인 실패: {e}")
    onnx_info = None

# 2. PyTorch 파일 확인
print("\n[2] PyTorch 파일 확인")
print("-" * 80)

try:
    import torch
    
    # State dict 로드
    state_dict = torch.load(pth_path, map_location='cpu')
    print(f"✅ PyTorch 모델 로드 성공: {pth_path}")
    
    print("\n📦 State Dict Keys:")
    conv_weights = {}
    conv_biases = {}
    for key in sorted(state_dict.keys()):
        shape = list(state_dict[key].shape)
        print(f"  - {key}: shape {shape}")
        
        if 'weight' in key and 'conv' in key:
            layer_num = key.replace('conv', '').replace('.weight', '')
            conv_weights[layer_num] = shape
        elif 'bias' in key and 'conv' in key:
            layer_num = key.replace('conv', '').replace('.bias', '')
            conv_biases[layer_num] = shape
    
    print("\n🔍 컨볼루션 레이어 분석:")
    for layer_num in sorted(conv_weights.keys()):
        weight_shape = conv_weights[layer_num]
        bias_shape = conv_biases.get(layer_num, None)
        
        # PyTorch Conv weight: [out_ch, in_ch, H, W]
        out_ch = weight_shape[0]
        in_ch = weight_shape[1]
        kernel_h = weight_shape[2]
        kernel_w = weight_shape[3]
        
        print(f"  - Conv{layer_num}:")
        print(f"    Weight: {weight_shape} → Output: {out_ch} channels, Input: {in_ch} channels, Kernel: {kernel_h}×{kernel_w}")
        if bias_shape:
            print(f"    Bias: {bias_shape} → {bias_shape[0]} values")
    
    pth_info = {
        'conv_weights': conv_weights,
        'conv_biases': conv_biases
    }
    
except ImportError:
    print("❌ PyTorch 라이브러리가 설치되지 않았습니다.")
    print("   설치: pip install torch")
    pth_info = None
except Exception as e:
    print(f"❌ PyTorch 파일 확인 실패: {e}")
    pth_info = None

# 3. finn_weights.h와 비교
print("\n[3] finn_weights.h와 비교")
print("-" * 80)

finn_weights_info = {
    'conv1': {'out_ch': 16, 'in_ch': 3, 'kernel': (3, 3)},
    'conv2': {'out_ch': 16, 'in_ch': 16, 'kernel': (3, 3)},
    'conv3': {'out_ch': 1, 'in_ch': 16, 'kernel': (3, 3)}
}

print("📋 finn_weights.h 정보:")
for layer_name, info in finn_weights_info.items():
    print(f"  - {layer_name}:")
    print(f"    Output: {info['out_ch']} channels, Input: {info['in_ch']} channels, Kernel: {info['kernel'][0]}×{info['kernel'][1]}")

# 비교
if pth_info:
    print("\n🔍 PyTorch와 finn_weights.h 비교:")
    for layer_num in sorted(pth_info['conv_weights'].keys()):
        pth_shape = pth_info['conv_weights'][layer_num]
        finn_key = f'conv{layer_num}'
        
        if finn_key in finn_weights_info:
            finn_info = finn_weights_info[finn_key]
            pth_out_ch = pth_shape[0]
            pth_in_ch = pth_shape[1]
            
            match = (pth_out_ch == finn_info['out_ch'] and 
                    pth_in_ch == finn_info['in_ch'])
            
            status = "✅ 일치" if match else "❌ 불일치"
            print(f"  - {finn_key}: {status}")
            if not match:
                print(f"    PyTorch: {pth_out_ch}→{pth_in_ch}, finn_weights.h: {finn_info['out_ch']}→{finn_info['in_ch']}")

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

print("📋 HLS 코드 정보:")
print(f"  - CH_IN: {hls_info['CH_IN']}")
print(f"  - CH_OUT: {hls_info['CH_OUT']}")
print(f"  - NUM_FILTERS (conv1): {hls_info['NUM_FILTERS']}")
print(f"  - NUM_FILTERS2 (conv2): {hls_info['NUM_FILTERS2']}")
print(f"  - NUM_FILTERS3 (conv3): {hls_info['NUM_FILTERS3']}")

# 검증
if onnx_info:
    print("\n🔍 ONNX와 HLS 코드 비교:")
    onnx_input_ch = onnx_info['input_shape'][1] if len(onnx_info['input_shape']) > 1 else None
    onnx_output_ch = onnx_info['output_shape'][1] if len(onnx_info['output_shape']) > 1 else None
    
    if onnx_input_ch:
        match_input = (onnx_input_ch == hls_info['CH_IN'])
        status = "✅ 일치" if match_input else "❌ 불일치"
        print(f"  - 입력 채널: {status} (ONNX: {onnx_input_ch}, HLS: {hls_info['CH_IN']})")
    
    if onnx_output_ch:
        match_output = (onnx_output_ch == hls_info['CH_OUT'])
        status = "✅ 일치" if match_output else "❌ 불일치"
        print(f"  - 출력 채널: {status} (ONNX: {onnx_output_ch}, HLS: {hls_info['CH_OUT']})")

if pth_info:
    print("\n🔍 PyTorch와 HLS 코드 비교:")
    # Conv1
    if '1' in pth_info['conv_weights']:
        pth_conv1 = pth_info['conv_weights']['1']
        match_conv1 = (pth_conv1[0] == hls_info['NUM_FILTERS'] and 
                      pth_conv1[1] == hls_info['CH_IN'])
        status = "✅ 일치" if match_conv1 else "❌ 불일치"
        print(f"  - Conv1: {status} (PyTorch: {pth_conv1[0]} filters, {pth_conv1[1]} in_ch / HLS: {hls_info['NUM_FILTERS']} filters, {hls_info['CH_IN']} in_ch)")
    
    # Conv2
    if '2' in pth_info['conv_weights']:
        pth_conv2 = pth_info['conv_weights']['2']
        match_conv2 = (pth_conv2[0] == hls_info['NUM_FILTERS2'])
        status = "✅ 일치" if match_conv2 else "❌ 불일치"
        print(f"  - Conv2: {status} (PyTorch: {pth_conv2[0]} filters / HLS: {hls_info['NUM_FILTERS2']} filters)")
    
    # Conv3
    if '3' in pth_info['conv_weights']:
        pth_conv3 = pth_info['conv_weights']['3']
        match_conv3 = (pth_conv3[0] == hls_info['NUM_FILTERS3'] and 
                      pth_conv3[1] == hls_info['NUM_FILTERS2'])
        status = "✅ 일치" if match_conv3 else "❌ 불일치"
        print(f"  - Conv3: {status} (PyTorch: {pth_conv3[0]} filters, {pth_conv3[1]} in_ch / HLS: {hls_info['NUM_FILTERS3']} filters, {hls_info['NUM_FILTERS2']} in_ch)")

# 5. 최종 결론
print("\n" + "=" * 80)
print("최종 결론")
print("=" * 80)

if onnx_info and pth_info:
    print("✅ 모든 파일 확인 완료")
    print("\n📝 확인 사항:")
    print("  1. ONNX 모델 구조 확인")
    print("  2. PyTorch 모델 구조 확인")
    print("  3. finn_weights.h와 비교")
    print("  4. HLS 코드 검증")
    print("\n💡 다음 단계:")
    print("  - 검증 결과를 바탕으로 HLS 코드 수정 여부 결정")
else:
    print("⚠️ 일부 파일 확인 실패")
    if not onnx_info:
        print("  - ONNX 파일 확인 실패 (라이브러리 설치 필요)")
    if not pth_info:
        print("  - PyTorch 파일 확인 실패 (라이브러리 설치 필요)")

print("\n" + "=" * 80)

