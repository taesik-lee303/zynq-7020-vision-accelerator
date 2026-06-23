#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
ONNX 모델 구조 직접 파싱
Netron 없이 ONNX 파일을 직접 읽어서 구조 분석
"""

import sys
import os

onnx_path = r"DOCS\deeplearning\pytorch,onnx\finn_residual_refine.onnx"

print("=" * 80)
print("ONNX 모델 구조 직접 파싱")
print("=" * 80)
print(f"파일: {onnx_path}\n")

try:
    import onnx
    import onnx.numpy_helper as numpy_helper
    
    # ONNX 모델 로드
    model = onnx.load(onnx_path)
    onnx.checker.check_model(model)
    print("OK: ONNX 모델 로드 성공\n")
    
    # 입력/출력 정보
    print("=" * 80)
    print("입력/출력 정보")
    print("=" * 80)
    
    for input_tensor in model.graph.input:
        shape = []
        for dim in input_tensor.type.tensor_type.shape.dim:
            if dim.dim_value > 0:
                shape.append(dim.dim_value)
            else:
                shape.append('?')
        print(f"Input: {input_tensor.name}")
        print(f"  Shape: {shape}")
        print()
    
    for output_tensor in model.graph.output:
        shape = []
        for dim in output_tensor.type.tensor_type.shape.dim:
            if dim.dim_value > 0:
                shape.append(dim.dim_value)
            else:
                shape.append('?')
        print(f"Output: {output_tensor.name}")
        print(f"  Shape: {shape}")
        print()
    
    # Conv 레이어 찾기
    print("=" * 80)
    print("Conv 레이어 정보")
    print("=" * 80)
    
    conv_nodes = []
    for i, node in enumerate(model.graph.node):
        if node.op_type == 'Conv':
            conv_nodes.append((i, node))
            
            print(f"\n[{i}] {node.name}")
            print(f"  Type: {node.op_type}")
            print(f"  Inputs: {node.input}")
            print(f"  Outputs: {node.output}")
            
            # Attributes
            attrs = {}
            for attr in node.attribute:
                if attr.type == onnx.AttributeProto.INTS:
                    attrs[attr.name] = list(attr.ints)
                elif attr.type == onnx.AttributeProto.INT:
                    attrs[attr.name] = attr.i
                elif attr.type == onnx.AttributeProto.STRING:
                    attrs[attr.name] = attr.s.decode('utf-8')
            
            if attrs:
                print(f"  Attributes:")
                for key, value in attrs.items():
                    print(f"    {key}: {value}")
            
            # 가중치 shape 확인
            for inp in node.input:
                if 'weight' in inp.lower():
                    # Initializer에서 찾기
                    for init in model.graph.initializer:
                        if init.name == inp:
                            weight_shape = list(init.dims)
                            print(f"  Weight shape: {weight_shape}")
                            if len(weight_shape) == 4:
                                print(f"    -> Output channels: {weight_shape[0]}, Input channels: {weight_shape[1]}")
                            break
    
    # Add 노드 찾기 (Residual Connection)
    print("\n" + "=" * 80)
    print("Add 노드 (Residual Connection 후보)")
    print("=" * 80)
    
    add_nodes = []
    for i, node in enumerate(model.graph.node):
        if node.op_type == 'Add':
            add_nodes.append((i, node))
            print(f"\n[{i}] {node.name}")
            print(f"  Type: {node.op_type}")
            print(f"  Inputs: {node.input}")
            print(f"  Outputs: {node.output}")
            
            # 각 입력이 어디서 오는지 추적
            print(f"  Input sources:")
            for inp in node.input:
                # 이 입력이 어떤 노드의 출력인지 찾기
                source_nodes = []
                for j, other_node in enumerate(model.graph.node):
                    if inp in other_node.output:
                        source_nodes.append((j, other_node.name, other_node.op_type))
                    # Initializer인지 확인
                    for init in model.graph.initializer:
                        if init.name == inp:
                            source_nodes.append(('init', init.name, 'Initializer'))
                
                if source_nodes:
                    print(f"    {inp}:")
                    for src in source_nodes:
                        if src[0] == 'init':
                            print(f"      -> {src[2]}: {src[1]}")
                        else:
                            print(f"      -> Node [{src[0]}] {src[1]} ({src[2]})")
                else:
                    print(f"    {inp}: (Graph input)")
    
    # conv3 이후 구조 추적
    print("\n" + "=" * 80)
    print("Conv3 이후 구조 추적")
    print("=" * 80)
    
    if conv_nodes:
        # 마지막 Conv 노드 찾기 (conv3)
        conv3_node = None
        for idx, node in conv_nodes:
            if 'conv3' in node.name.lower():
                conv3_node = node
                print(f"Conv3 노드: {node.name}")
                print(f"  Output: {node.output[0]}")
                break
        
        if conv3_node:
            # conv3 출력이 어디로 가는지 추적
            conv3_output = conv3_node.output[0]
            print(f"\nConv3 출력 ({conv3_output})이 연결된 노드:")
            
            connected_nodes = []
            for i, node in enumerate(model.graph.node):
                if conv3_output in node.input:
                    connected_nodes.append((i, node))
                    print(f"  [{i}] {node.name} ({node.op_type})")
            
            # 각 연결된 노드의 출력 추적
            print(f"\n연결된 노드들의 출력 추적:")
            for idx, node in connected_nodes:
                print(f"\n  [{idx}] {node.name} ({node.op_type})")
                print(f"    Output: {node.output}")
                
                # 이 출력이 어디로 가는지
                for out in node.output:
                    next_nodes = []
                    for j, other_node in enumerate(model.graph.node):
                        if out in other_node.input:
                            next_nodes.append((j, other_node.name, other_node.op_type))
                    
                    if next_nodes:
                        print(f"      {out} ->")
                        for next_node in next_nodes:
                            print(f"        [{next_node[0]}] {next_node[1]} ({next_node[2]})")
                    else:
                        # Graph output인지 확인
                        for graph_out in model.graph.output:
                            if out == graph_out.name:
                                print(f"      {out} -> Graph Output")
    
    # Input에서 Output까지 경로 추적
    print("\n" + "=" * 80)
    print("Input에서 Output까지 주요 경로")
    print("=" * 80)
    
    input_name = model.graph.input[0].name
    output_name = model.graph.output[0].name
    
    print(f"Input: {input_name}")
    print(f"Output: {output_name}")
    
    # 간단한 경로 추적 (Conv 노드 중심)
    print(f"\n주요 Conv 경로:")
    for idx, node in conv_nodes:
        print(f"  Conv[{idx}]: {node.name}")
        print(f"    Input: {node.input[0]}")
        print(f"    Output: {node.output[0]}")
    
    # Add 노드가 conv3 출력과 input을 연결하는지 확인
    print(f"\n" + "=" * 80)
    print("Residual Connection 확인")
    print("=" * 80)
    
    if conv3_node and add_nodes:
        conv3_output = conv3_node.output[0]
        input_name = model.graph.input[0].name
        
        print(f"Conv3 출력: {conv3_output}")
        print(f"Input: {input_name}")
        print()
        
        for idx, add_node in add_nodes:
            print(f"Add 노드 [{idx}]: {add_node.name}")
            print(f"  Inputs: {add_node.input}")
            
            # conv3 출력이 Add 노드의 입력인지 확인
            has_conv3 = conv3_output in add_node.input
            # input이 Add 노드의 입력인지 확인 (직접 또는 간접)
            has_input = False
            input_path = []
            
            for inp in add_node.input:
                if inp == input_name:
                    has_input = True
                    input_path.append(f"Direct: {inp}")
                else:
                    # 이 입력이 input에서 오는지 추적
                    # 간단한 추적: initializer가 아닌 경우
                    for init in model.graph.initializer:
                        if init.name == inp:
                            break
                    else:
                        # 노드 출력인 경우, 그 노드의 입력 추적
                        for j, other_node in enumerate(model.graph.node):
                            if inp in other_node.output:
                                # 이 노드의 입력이 input인지 확인
                                if input_name in other_node.input:
                                    has_input = True
                                    input_path.append(f"Via [{j}] {other_node.name}: {inp}")
                                break
            
            if has_conv3 and has_input:
                print(f"  *** Residual Connection 발견! ***")
                print(f"    Conv3 출력과 Input이 모두 이 Add 노드에 연결됨")
                print(f"    Input 경로: {input_path}")
            elif has_conv3:
                print(f"  Conv3 출력은 연결됨, Input은 연결 안됨")
            elif has_input:
                print(f"  Input은 연결됨, Conv3 출력은 연결 안됨")
            else:
                print(f"  Conv3 출력과 Input 모두 연결 안됨")
            print()
    
    print("=" * 80)
    print("분석 완료")
    print("=" * 80)
    
except ImportError:
    print("ERROR: ONNX 라이브러리가 설치되지 않았습니다.")
    print("   설치: pip install onnx")
except Exception as e:
    print(f"ERROR: {e}")
    import traceback
    traceback.print_exc()

