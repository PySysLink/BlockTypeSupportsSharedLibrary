#include <stdexcept>
#include <string>
#include <tuple>

#include "SharedLibraryBlockApi.h"

namespace
{
    std::tuple<double, int> Compute(
        std::shared_ptr<PySysLinkBase::SampleTime>,
        double currentTime,
        bool isMinorStep,
        int inputA,
        bool enabled,
        double inputB)
    {
        return {
            enabled ? inputA * inputB + currentTime : 0.0,
            isMinorStep ? inputA + 1 : inputA};
    }

    std::vector<double> ZeroCrossings(
        std::shared_ptr<PySysLinkBase::SampleTime>,
        double currentTime,
        int inputA,
        bool,
        const double& inputB)
    {
        return {inputB - inputA, inputB - currentTime};
    }

    double SingleZeroCrossing(const std::shared_ptr<PySysLinkBase::SampleTime>&, double, int, bool, double inputB)
    {
        return inputB;
    }
}

extern "C" void computeTypedTestBlock(
    const std::shared_ptr<PySysLinkBase::SampleTime>& sampleTime,
    double currentTime,
    bool isMinorStep,
    const std::vector<BlockTypeSupports::SharedLibrarySupport::SignalValue>& inputs,
    std::vector<BlockTypeSupports::SharedLibrarySupport::SignalValue>& outputs)
{
    BlockTypeSupports::SharedLibrarySupport::InvokeTypedFunction<&Compute>(
        sampleTime, currentTime, isMinorStep, inputs, outputs);
}

extern "C" void typedTestBlockZeroCrossings(
    const std::shared_ptr<PySysLinkBase::SampleTime>& sampleTime,
    double currentTime,
    const std::vector<BlockTypeSupports::SharedLibrarySupport::SignalValue>& inputs,
    std::vector<double>& values)
{
    BlockTypeSupports::SharedLibrarySupport::InvokeTypedZeroCrossings<&ZeroCrossings>(
        sampleTime, currentTime, inputs, values);
}

extern "C" void typedTestBlockSingleZeroCrossing(
    const std::shared_ptr<PySysLinkBase::SampleTime>& sampleTime,
    double currentTime,
    const std::vector<BlockTypeSupports::SharedLibrarySupport::SignalValue>& inputs,
    std::vector<double>& values)
{
    BlockTypeSupports::SharedLibrarySupport::InvokeTypedZeroCrossings<&SingleZeroCrossing>(
        sampleTime, currentTime, inputs, values);
}

// The other functions use the common signature directly

using BlockTypeSupports::SharedLibrarySupport::SignalValue;
using SampleTimePointer = std::shared_ptr<PySysLinkBase::SampleTime>;

extern "C" void copyInputs(const SampleTimePointer&, double, bool, const std::vector<SignalValue>& inputs, std::vector<SignalValue>& outputs)
{
    outputs = inputs;
}

extern "C" void describeCall(const SampleTimePointer& sampleTime, double currentTime, bool, const std::vector<SignalValue>&, std::vector<SignalValue>& outputs)
{
    outputs[0] = std::to_string(sampleTime->GetDiscreteSampleTime()) + " " + std::to_string(currentTime);
}

extern "C" void throwError(const SampleTimePointer&, double, bool, const std::vector<SignalValue>&, std::vector<SignalValue>&)
{
    throw std::runtime_error("block failure");
}

extern "C" void removeOutputs(const SampleTimePointer&, double, bool, const std::vector<SignalValue>&, std::vector<SignalValue>& outputs)
{
    outputs.clear();
}
