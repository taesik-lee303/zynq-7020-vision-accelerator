#!/usr/bin/env python3
"""
ONNX 파일 분석 스크립트
finn_residual_refine.onnx 파일의 구조를 분석하여 HLS 코드 수정에 필요한 정보를 제공합니다.
"""

import onnx
import numpy as np
import sys
import os

def analyze_onnx(onnx_path):
    """ONNX 모델 분석"""
    print(f"Loading ONNX model: {onnx_path}")
    try:
        model = onnx.load(onnx_path)
        onnx.checker.check_model(model)
        print("✓ ONNX model is valid\n")
    except Exception as e:
        print(f"✗ Error loading ONNX model: {e}")
        return
    
    # 입력 정보
    print("=" * 60)
    print("INPUT INFORMATION")
    print("=" * 60)
    for input_tensor in model.graph.input:
        print(f"Name: {input_tensor.name}")
        shape = []
        for dim in input_tensor.type.tensor_type.shape.dim:
            if dim.dim_value:
                shape.append(dim.dim_value)
            elif dim.dim_param:
                shape.append(dim.dim_param)
            else:
                shape.append("?")
        print(f"Shape: {shape}")
        print(f"Type: {input_tensor.type.tensor_type.elem_type}")
        print()
    
    # 출력 정보
    print("=" * 60)
    print("OUTPUT INFORMATION")
    print("=" * 60)
    for output_tensor in model.graph.output:
        print(f"Name: {output_tensor.name}")
        shape = []
        for dim in output_tensor.type.tensor_type.shape.dim:
            if dim.dim_value:
                shape.append(dim.dim_value)
            elif dim.dim_param:
                shape.append(dim.dim_param)
            else:
                shape.append("?")
        print(f"Shape: {shape}")
        print(f"Type: {output_tensor.type.tensor_type.elem_type}")
        print()
    
    # 레이어 정보
    print("=" * 60)
    print("LAYER INFORMATION")
    print("=" * 60)
    conv_layers = []
    add_layers = []
    relu_layers = []
    
    for node in model.graph.node:
        if node.op_type == "Conv":
            conv_layers.append(node)
            print(f"Conv: {node.name}")
            print(f"  Inputs: {[i for i in node.input]}")
            print(f"  Outputs: {[o for o in node.output]}")
            # Attribute 정보
            for attr in node.attribute:
                if attr.name == "kernel_shape":
                    print(f"  Kernel: {list(attr.ints)}")
                elif attr.name == "strides":
                    print(f"  Strides: {list(attr.ints)}")
                elif attr.name == "pads":
                    print(f"  Pads: {list(attr.ints)}")
            print()
        elif node.op_type == "Add":
            add_layers.append(node)
            print(f"Add (Residual Connection?): {node.name}")
            print(f"  Inputs: {[i for i in node.input]}")
            print(f"  Outputs: {[o for o in node.output]}")
            print()
        elif node.op_type == "Relu":
            relu_layers.append(node)
    
    print(f"\nSummary:")
    print(f"  Conv layers: {len(conv_layers)}")
    print(f"  Add layers: {len(add_layers)}")
    print(f"  Relu layers: {len(relu_layers)}")
    
    # Residual Connection 확인
    if add_layers:
        print(f"\n⚠ Residual Connection detected!")
        print(f"  Number of Add operations: {len(add_layers)}")
    else:
        print(f"\n✓ No Residual Connection detected")
    
    # 가중치 정보
    print("\n" + "=" * 60)
    print("WEIGHT INFORMATION")
    print("=" * 60)
    weights = {}
    for initializer in model.graph.initializer:
        weight_array = onnx.numpy_helper.to_array(initializer)
        weights[initializer.name] = weight_array
        print(f"{initializer.name}:")
        print(f"  Shape: {weight_array.shape}")
        print(f"  Dtype: {weight_array.dtype}")
        print(f"  Min: {weight_array.min()}, Max: {weight_array.max()}")
        print()
    
    # HLS 코드 수정 가이드
    print("=" * 60)
    print("HLS CODE MODIFICATION GUIDE")
    print("=" * 60)
    
    # 입력 크기 추출
    if model.graph.input:
        input_shape = []
        for dim in model.graph.input[0].type.tensor_type.shape.dim:
            if dim.dim_value:
                input_shape.append(dim.dim_value)
        
        if len(input_shape) >= 4:
            # NCHW 형식 가정
            batch, channels, height, width = input_shape[0], input_shape[1], input_shape[2], input_shape[3]
            print(f"Input size: {height}×{width}×{channels}")
            print(f"  → BLOCK_SIZE = {height} (or {width} if square)")
            print(f"  → CH_IN = {channels}")
    
    # 출력 크기 추출
    if model.graph.output:
        output_shape = []
        for dim in model.graph.output[0].type.tensor_type.shape.dim:
            if dim.dim_value:
                output_shape.append(dim.dim_value)
        
        if len(output_shape) >= 4:
            batch, channels, height, width = output_shape[0], output_shape[1], output_shape[2], output_shape[3]
            print(f"Output size: {height}×{width}×{channels}")
            print(f"  → CH_OUT = {channels}")
    
    # 컨볼루션 레이어 필터 수
    if conv_layers:
        print(f"\nConvolution layers:")
        for i, conv in enumerate(conv_layers, 1):
            # 가중치 이름 추정 (보통 "weight" 포함)
            weight_name = None
            for w_name in weights.keys():
                if conv.name.lower() in w_name.lower() or "weight" in w_name.lower():
                    weight_name = w_name
                    break
            
            if weight_name and weight_name in weights:
                w = weights[weight_name]
                if len(w.shape) >= 4:
                    # [out_channels, in_channels, kernel_h, kernel_w]
                    out_ch, in_ch = w.shape[0], w.shape[1]
                    print(f"  Conv{i}: {in_ch} → {out_ch} channels")
                    print(f"    → NUM_FILTERS{i} = {out_ch}")
            else:
                print(f"  Conv{i}: (weight info not found)")

if __name__ == "__main__":
    # ONNX 파일 경로
    onnx_paths = [
        "DOCS/deeplearning/finn_residual_refine.onnx",
        "DOCS/deeplearning/pytorch,onnx/finn_residual_refine.onnx"
    ]
    
    # 사용 가능한 파일 찾기
    onnx_file = None
    for path in onnx_paths:
        if os.path.exists(path):
            onnx_file = path
            break
    
    if not onnx_file:
        print("Error: ONNX file not found!")
        print("Searched paths:")
        for path in onnx_paths:
            print(f"  - {path}")
        sys.exit(1)
    
    analyze_onnx(onnx_file)
