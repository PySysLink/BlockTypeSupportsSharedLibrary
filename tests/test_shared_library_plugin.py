"""Tests of the toolkit plugin. They build libraries, so the packages of the engine and of this support are needed."""

import ctypes
import sys
from pathlib import Path

import pytest

from pysyslink_toolkit.HighLevelBlock import HighLevelBlock
from pysyslink_toolkit.PortType import FullySupportedSignalValueType, PortType
from pysyslink_toolkit.block_libraries.ParseBlockLibraries import load_block_library_plugins_from_paths

PLUGIN_DIRECTORY = Path(__file__).resolve().parents[1] / "toolkit_shared_library_plugin"
sys.path.insert(0, str(PLUGIN_DIRECTORY))
from shared_library_plugin import SharedLibraryPlugin


@pytest.fixture
def pslk_path(tmp_path):
    path = tmp_path / "system.pslk"
    path.touch()
    return path


def create_block(block_type, properties):
    return HighLevelBlock(
        id=f"test-{block_type}",
        label=f"test {block_type}",
        input_ports=1,
        input_port_types=[PortType(signal_value_type=FullySupportedSignalValueType.Int)],
        output_ports=1,
        output_port_types=[PortType(signal_value_type=FullySupportedSignalValueType.Double)],
        block_library="shared_library_plugin",
        block_type=block_type,
        properties={
            **{name: {"type": "string", "value": value} for name, value in properties.items()},
            "SampleTime": {"type": "double", "value": 0.25},
        },
    )


def compile_block(block_type, pslk_path, **properties):
    return SharedLibraryPlugin(None)._compile_block(create_block(block_type, properties), str(pslk_path))


def check_low_level_block(structure, zero_crossings_name=""):
    assert len(structure.blocks) == 1
    block = structure.blocks[0]
    assert block.block_class == "SharedLibraryBlocks/SharedLibrary"
    assert block.extra["ComputeFunctionName[string]"] == "computeBlock"
    assert block.extra["ZeroCrossingsFunctionName[string]"] == zero_crossings_name
    assert block.extra["SampleTime[double]"] == 0.25
    assert Path(block.extra["SharedLibraryPath[string]"]).is_file()
    assert structure.port_map == {("input", 0): (block.id, 0), ("output", 0): (block.id, 0)}


def test_ports_have_a_number_if_there_are_several(pslk_path):
    plugin = next(
        plugin for plugin in load_block_library_plugins_from_paths([str(PLUGIN_DIRECTORY)])
        if Path(plugin.block_library_plugin_config.yaml_filename).parent == PLUGIN_DIRECTORY
    )
    for types, labels in ((["double"], [""]), (["double", "int"], ["1", "2"]), ([], [])):
        block = create_block("CppBlockEmbedded", {})
        block.properties.update({name: {"type": "enum[]", "value": types} for name in ("InputPortTypes", "OutputPortTypes")})
        render = plugin.get_block_render_information(block, str(pslk_path))
        assert render.input_port_labels == render.output_port_labels == labels


def test_embedded_code(pslk_path):
    code = """
std::tuple<double> computeOutputs(
    std::shared_ptr<PySysLinkBase::SampleTime>,
    double currentTime,
    bool,
    int input)
{
    return {currentTime + input};
}
"""
    check_low_level_block(compile_block("CppBlockEmbedded", pslk_path, Code=code, ComputeFunctionName="computeBlock"))


def test_embedded_zero_crossings_are_exported(pslk_path):
    code = """
std::tuple<double> computeOutputs(
    std::shared_ptr<PySysLinkBase::SampleTime>, double, bool, int input)
{
    return {input > 1 ? 1.0 : 0.0};
}

double zeroCrossings(
    std::shared_ptr<PySysLinkBase::SampleTime>, double currentTime, int input)
{
    return input - currentTime;
}
"""
    structure = compile_block("CppBlockEmbedded", pslk_path, Code=code, ComputeFunctionName="computeBlock")
    check_low_level_block(structure, "computeBlockZeroCrossings")
    library = ctypes.CDLL(structure.blocks[0].extra["SharedLibraryPath[string]"])
    assert hasattr(library, "computeBlockZeroCrossings")


@pytest.mark.parametrize("code, expected", [
    ("double zeroCrossings(int) { return 1; }", True),
    ("double zeroCrossings\n  (int) { return 1; }", True),
    ("// it's\ndouble zeroCrossings(int) { return 1; }", True),
    ("// double zeroCrossings(int)", False),
    ("/* double\nzeroCrossings(int) */", False),
    ('auto text = "say \\"hi\\" to zeroCrossings()";', False),
    ("char c = '\"'; double zeroCrossings(int) { return 1; }", True),
    ("double myzeroCrossings(int) { return 1; }", False),
    ("", False),
])
def test_zero_crossings_are_only_detected_in_code(code, expected):
    assert SharedLibraryPlugin._defines_zero_crossings(code) == expected


def test_errors(pslk_path):
    with pytest.raises(ValueError, match="non-empty Code"):
        compile_block("CppBlockEmbedded", pslk_path, Code=" ")
    with pytest.raises(ValueError, match="valid C\\+\\+ identifier"):
        compile_block("CppBlockEmbedded", pslk_path, Code="x", ComputeFunctionName="a b")
    with pytest.raises(RuntimeError, match="Failed to build the C\\+\\+ block(.*\\n)*.*not_defined"):
        compile_block("CppBlockEmbedded", pslk_path, Code="int computeOutputs() { return not_defined; }")
    with pytest.raises(FileNotFoundError, match="must contain CMakeLists.txt"):
        compile_block("CMakeBlock", pslk_path, ProjectDirectory="missing")


def test_cmake_project(pslk_path):
    project = pslk_path.parent / "source"
    project.mkdir()
    (project / "CMakeLists.txt").write_text(
        "cmake_minimum_required(VERSION 3.16)\n"
        "project(TestUserBlock LANGUAGES CXX)\n"
        "find_package(PySysLinkBase REQUIRED)\n"
        "find_package(BlockTypeSupportsSharedLibrarySupport REQUIRED)\n"
        "add_library(pysyslink_block SHARED "
        "${CMAKE_SOURCE_DIR}/block.cpp)\n"
        "target_include_directories(pysyslink_block PRIVATE "
        "${BLOCK_TYPE_SUPPORTS_SHARED_LIBRARY_SUPPORT_INCLUDE_DIRS})\n"
        "target_link_libraries(pysyslink_block PRIVATE "
        "PySysLinkBase::PySysLinkBase)\n",
        encoding="utf-8",
    )
    (project / "block.cpp").write_text(
        """
#include <BlockTypeSupports/SharedLibrarySupport/SharedLibraryBlockApi.h>

extern "C" void computeBlock(
    const std::shared_ptr<PySysLinkBase::SampleTime>&,
    double,
    bool,
    const std::vector<BlockTypeSupports::SharedLibrarySupport::SignalValue>& inputs,
    std::vector<BlockTypeSupports::SharedLibrarySupport::SignalValue>& outputs)
{
    outputs[0] = static_cast<double>(std::get<int>(inputs[0]));
}
""",
        encoding="utf-8",
    )
    structure = compile_block(
        "CMakeBlock", pslk_path, ProjectDirectory="source", TargetName="pysyslink_block",
        ComputeFunctionName="computeBlock", ZeroCrossingsFunctionName="blockEvents",
    )
    check_low_level_block(structure, "blockEvents")
