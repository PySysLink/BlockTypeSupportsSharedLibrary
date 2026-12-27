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
