#include <gtest/gtest.h>

#include <complex>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include <PySysLinkBase/PortsAndSignalValues/SignalValue.h>
#include <PySysLinkBase/SampleTime.h>
#include <PySysLinkBase/SpdlogManager.h>

#include "BlockFactorySharedLibrary.h"
#include "LoggerInstance.h"

using namespace PySysLinkBase;
using BlockTypeSupports::SharedLibrarySupport::BlockFactorySharedLibrary;

namespace
{
    using Configuration = std::map<std::string, ConfigurationValue>;
    using Names = std::vector<std::string>;
    using Block = std::shared_ptr<ISimulationBlock>;

    class SharedLibrary : public testing::Test
    {
        protected:
            void SetUp() override
            {
                BlockTypeSupports::SharedLibrarySupport::LoggerInstance::SetLogger(std::make_shared<spdlog::logger>("test"));
            }

            static Block CreateBlock(const std::string& functionName, const Names& inputTypes, const Names& outputTypes, Configuration changes = {})
            {
                const auto getPortTypes = [](const Names& types) {
                    Names portTypes;
                    for (const auto& type : types)
                    {
                        portTypes.push_back("FullySupportedSignalValue." + type);
                    }
                    return portTypes;
                };
                changes.insert({
                    {"Name", std::string("block")}, {"Id", std::string("block")}, {"BlockClass", std::string("SharedLibraryBlocks/SharedLibrary")},
                    {"InputPortNumber", static_cast<int>(inputTypes.size())}, {"OutputPortNumber", static_cast<int>(outputTypes.size())},
                    {"InputPortTypes", getPortTypes(inputTypes)}, {"OutputPortTypes", getPortTypes(outputTypes)},
                    {"SampleTime", 0.1}, {"SharedLibraryPath", std::string(TEST_PLUGIN_PATH)}, {"ComputeFunctionName", functionName}});
                return BlockFactorySharedLibrary({}).CreateBlock(changes, nullptr);
            }

            static Block CreateTypedBlock(const Configuration& changes = {})
            {
                auto block = CreateBlock("computeTypedTestBlock", {"int", "bool", "double"}, {"double", "int"}, changes);
                SetInput(block, 0, 4);
                SetInput(block, 1, true);
                SetInput(block, 2, 2.5);
                return block;
            }

            template <typename T>
            static void SetInput(const Block& block, int index, const T& value)
            {
                block->GetInputPorts()[index]->SetValue(std::make_shared<SignalValue<T>>(value));
            }

            template <typename T>
            static T GetOutput(const Block& block, int index)
            {
                return block->GetOutputPorts()[index]->GetValue()->TryCastToTyped<T>()->GetPayload();
            }

            static std::vector<double> GetZeroCrossings(const std::string& functionName)
            {
                std::vector<double> values;
                for (const auto& event : CreateTypedBlock({{"ZeroCrossingsFunctionName", functionName}})->GetEvents(std::make_shared<SampleTime>(continuous, 0), 3.0, {}))
                {
                    values.push_back(event.first);
                }
                return values;
            }

            static void ExpectError(const std::string& message, const std::function<void()>& function)
            {
                try
                {
                    function();
                    ADD_FAILURE() << "There was no error, expected: " << message;
                }
                catch (const std::exception& e)
                {
                    EXPECT_NE(std::string(e.what()).find(message), std::string::npos) << e.what();
                }
            }
    };
}

TEST_F(SharedLibrary, TypedFunction)
{
    const auto block = this->CreateTypedBlock();
    block->ComputeOutputsOfBlock(block->GetSampleTime(), 3.0);
    EXPECT_EQ(this->GetOutput<double>(block, 0), 13.0);
    EXPECT_EQ(this->GetOutput<int>(block, 1), 4);
    block->ComputeOutputsOfBlock(block->GetSampleTime(), 3.0, true);
    EXPECT_EQ(this->GetOutput<int>(block, 1), 5);
}

TEST_F(SharedLibrary, AllTheTypes)
{
    const Names types = {"int", "double", "bool", "complex_double", "string", "matrix<int>", "matrix<double>", "matrix<bool>", "matrix<complex_double>"};
    const auto block = this->CreateBlock("copyInputs", types, types);
    const IntMatrix integers = IntMatrix::Random(2, 3);
    const DoubleMatrix doubles = DoubleMatrix::Random(3, 1);
    const BoolMatrix booleans = BoolMatrix::Constant(1, 2, true);
    const ComplexMatrix complexes = ComplexMatrix::Random(2, 2);
    this->SetInput(block, 0, -3);
    this->SetInput(block, 1, 1.5);
    this->SetInput(block, 2, true);
    this->SetInput(block, 3, std::complex<double>(1, -2));
    this->SetInput(block, 4, std::string("text"));
    this->SetInput(block, 5, integers);
    this->SetInput(block, 6, doubles);
    this->SetInput(block, 7, booleans);
    this->SetInput(block, 8, complexes);
    block->ComputeOutputsOfBlock(block->GetSampleTime(), 0);
    EXPECT_EQ(this->GetOutput<int>(block, 0), -3);
    EXPECT_EQ(this->GetOutput<double>(block, 1), 1.5);
    EXPECT_EQ(this->GetOutput<bool>(block, 2), true);
    EXPECT_EQ(this->GetOutput<std::complex<double>>(block, 3), std::complex<double>(1, -2));
    EXPECT_EQ(this->GetOutput<std::string>(block, 4), "text");
    EXPECT_EQ(this->GetOutput<IntMatrix>(block, 5), integers);
    EXPECT_EQ(this->GetOutput<DoubleMatrix>(block, 6), doubles);
    EXPECT_EQ(this->GetOutput<BoolMatrix>(block, 7), booleans);
    EXPECT_EQ(this->GetOutput<ComplexMatrix>(block, 8), complexes);
}

TEST_F(SharedLibrary, SampleTimeAndTimeReachTheFunction)
{
    const auto block = this->CreateBlock("describeCall", {}, {"string"});
    block->ComputeOutputsOfBlock(block->GetSampleTime(), 2.5);
    EXPECT_EQ(this->GetOutput<std::string>(block, 0), "0.100000 2.500000");
}

TEST_F(SharedLibrary, ZeroCrossings)
{
    EXPECT_TRUE(this->CreateTypedBlock()->GetEvents(nullptr, 3.0, {}).empty());
    EXPECT_TRUE(this->GetZeroCrossings("").empty());
    EXPECT_EQ(this->GetZeroCrossings("typedTestBlockZeroCrossings"), (std::vector<double>{-1.5, -0.5}));
    EXPECT_EQ(this->GetZeroCrossings("typedTestBlockSingleZeroCrossing"), (std::vector<double>{2.5}));
}

TEST_F(SharedLibrary, InheritedSampleTime)
{
    const auto sampleTime = this->CreateTypedBlock({{"SampleTime", -1.0}})->GetSampleTime();
    EXPECT_EQ(sampleTime->GetSampleTimeType(), inherited);
    EXPECT_EQ(sampleTime->GetSupportedSampleTimeTypesForInheritance().size(), 2);
}

TEST_F(SharedLibrary, WrongConfiguration)
{
    this->ExpectError("Failed to find compute function 'missing'", [&] { this->CreateBlock("missing", {}, {}); });
    this->ExpectError("Failed to find zero crossings function 'missing'", [&] { this->GetZeroCrossings("missing"); });
    this->ExpectError("Failed to load shared block library '/missing.so'", [&] { this->CreateTypedBlock({{"SharedLibraryPath", std::string("/missing.so")}}); });
    this->ExpectError("SampleTime must be greater than 0", [&] { this->CreateTypedBlock({{"SampleTime", 0.0}}); });
    this->ExpectError("Block class not supported", [&] { this->CreateTypedBlock({{"BlockClass", std::string("SharedLibraryBlocks/Other")}}); });
}

TEST_F(SharedLibrary, ErrorsOfTheFunction)
{
    const auto expectComputeError = [&](const std::string& message, const std::string& functionName, const Names& inputTypes, const Names& outputTypes) {
        const auto block = this->CreateBlock(functionName, inputTypes, outputTypes);
        this->ExpectError(message, [&] { block->ComputeOutputsOfBlock(block->GetSampleTime(), 0); });
    };
    expectComputeError("block failure", "throwError", {}, {});
    expectComputeError("changed the output vector size", "removeOutputs", {}, {"int"});
    expectComputeError("input count does not match", "computeTypedTestBlock", {"int"}, {"double", "int"});
    expectComputeError("arguments of the SharedLibrary compute function are not the ones", "computeTypedTestBlock", {"int", "bool", "int"}, {"double", "int"});
    expectComputeError("output of the SharedLibrary compute function is not the one", "copyInputs", {"int"}, {"double"});
}
