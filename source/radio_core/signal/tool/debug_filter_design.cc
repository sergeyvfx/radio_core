// Copyright (c) 2026 radio core authors
//
// SPDX-License-Identifier: MIT

// Debug tool which designs and prints filter to the standard output as a
// sequence of floating point values denoting the filter taps.
//
// This tool is only supposed to be used when working on the filter design code
// to ease visualization of filters.
//
// Can be used together with the plot_fir.py tool:
//
//   ./bin/tool/debug_filter_design ... && ../source/tool/plot_fir.py

#include <cstdlib>
#include <span>
#include <variant>
#include <vector>

#include <argparse/argparse.hpp>

#include "radio_core/base/unreachable.h"
#include "radio_core/signal/filter_design.h"
#include "radio_core/signal/window.h"

namespace radio_core::signal {
namespace {

using std::cerr;
using std::cout;
using std::endl;

struct WindowOptions {
  Window window{Window::kBoxcar};
  float kaiser_beta{1.0f};
};

struct LowpassOptions {
  WindowOptions window_options;

  int num_taps{0};
  float sample_rate{0};
  float cutoff_frequency{0};
};

struct BandpassOptions {
  WindowOptions window_options;

  int num_taps{0};
  float sample_rate{0};
  float cutoff_frequency_start{0};
  float cutoff_frequency_end{0};
};

struct CLIOptions {
  std::variant<LowpassOptions, BandpassOptions> filter_options;
};

void AddWindowOptions(argparse::ArgumentParser& parser) {
  parser.add_argument("--window")
      .help("Window applied on the filter")
      .required()
      .choices("boxcar",
               "triangular",
               "hann",
               "hamming",
               "optimal_hamming",
               "blackman",
               "cosine",
               "kaiser");

  parser.add_argument("--kaiser-beta")
      .help("Parameter Beta for Kaiser window. Required when window is kaiser")
      .scan<'g', float>();
}

void ParseWindowOptions(const argparse::ArgumentParser& parser,
                        WindowOptions& window_options) {
  const std::string window = parser.get("window");
  if (window == "boxcar") {
    window_options.window = Window::kBoxcar;
  } else if (window == "triangular") {
    window_options.window = Window::kTriangular;
  } else if (window == "hann") {
    window_options.window = Window::kHann;
  } else if (window == "hamming") {
    window_options.window = Window::kHamming;
  } else if (window == "optimal_hamming") {
    window_options.window = Window::kOptimalHamming;
  } else if (window == "blackman") {
    window_options.window = Window::kBlackman;
  } else if (window == "cosine") {
    window_options.window = Window::kCosine;
  } else if (window == "kaiser") {
    window_options.window = Window::kKaiser;
  } else {
    // Note: this should actually be handled via the choices().
    std::cerr << "Error: unknown window type: " << window << std::endl;
    ::exit(1);
  }

  if (window_options.window == Window::kKaiser) {
    if (!parser.is_used("--kaiser-beta")) {
      throw std::runtime_error(
          "--kaiser-beta is required when --window is 'kaiser'");
    }

    window_options.kaiser_beta = parser.get<float>("kaiser-beta");
  }
}

// Parse command line arguments and return parsed result.
// MOTE: No sanity check on the options is done here.
auto ParseCLIAndGetOptions(const int argc, char** argv) -> CLIOptions {
  argparse::ArgumentParser program(
      "debug_filter_design", "0.1", argparse::default_arguments::help);

  // Low-pass filter.
  argparse::ArgumentParser lowpass_cmd("lowpass");
  lowpass_cmd.add_description("Design lowpass filter");
  lowpass_cmd.add_argument("--num-taps")
      .help("The number of taps of the filter")
      .required()
      .scan<'i', int>();
  lowpass_cmd.add_argument("--sample-rate")
      .help("Sample rate of the signal to filter (Hz)")
      .required()
      .scan<'g', float>();
  lowpass_cmd.add_argument("--cutoff-frequency")
      .help("Cutoff frequency of the filter (Hz)")
      .required()
      .scan<'g', float>();
  AddWindowOptions(lowpass_cmd);
  program.add_subparser(lowpass_cmd);

  // Bandpass filter.
  argparse::ArgumentParser bandpass_cmd("bandpass");
  bandpass_cmd.add_description("Design bandpass filter");
  bandpass_cmd.add_argument("--num-taps")
      .help("The number of taps of the filter")
      .required()
      .scan<'i', int>();
  bandpass_cmd.add_argument("--sample-rate")
      .help("Sample rate of the signal to filter (Hz)")
      .required()
      .scan<'g', float>();
  bandpass_cmd.add_argument("--cutoff-frequency-start")
      .help("Start cutoff frequency of the filter (Hz)")
      .required()
      .scan<'g', float>();
  bandpass_cmd.add_argument("--cutoff-frequency-end")
      .help("End cutoff frequency of the filter (Hz)")
      .required()
      .scan<'g', float>();
  AddWindowOptions(bandpass_cmd);
  program.add_subparser(bandpass_cmd);

  CLIOptions options;

  try {
    program.parse_args(argc, argv);

    if (program.is_subcommand_used("lowpass")) {
      LowpassOptions lowpass_options;
      lowpass_options.num_taps = lowpass_cmd.get<int>("--num-taps");
      lowpass_options.sample_rate = lowpass_cmd.get<float>("--sample-rate");
      lowpass_options.cutoff_frequency =
          lowpass_cmd.get<float>("--cutoff-frequency");
      ParseWindowOptions(lowpass_cmd, lowpass_options.window_options);
      options.filter_options = lowpass_options;
    } else if (program.is_subcommand_used("bandpass")) {
      BandpassOptions bandpass_options;
      bandpass_options.num_taps = bandpass_cmd.get<int>("--num-taps");
      bandpass_options.sample_rate = bandpass_cmd.get<float>("--sample-rate");
      bandpass_options.cutoff_frequency_start =
          bandpass_cmd.get<float>("--cutoff-frequency-start");
      bandpass_options.cutoff_frequency_end =
          bandpass_cmd.get<float>("--cutoff-frequency-end");
      ParseWindowOptions(bandpass_cmd, bandpass_options.window_options);
      options.filter_options = bandpass_options;
    } else {
      Unreachable();
    }
  } catch (const std::runtime_error& err) {
    cerr << err.what() << endl;
    cerr << endl << program;
    ::exit(1);
  }

  return options;
}

template <class Pred>
void InvokeWthWindowEquation(const WindowOptions& options, Pred pred) {
  switch (options.window) {
    case Window::kBoxcar: pred(WindowEquation<float, Window::kBoxcar>()); break;
    case Window::kTriangular:
      pred(WindowEquation<float, Window::kTriangular>());
      break;
    case Window::kHann: pred(WindowEquation<float, Window::kHann>()); break;
    case Window::kHamming:
      pred(WindowEquation<float, Window::kHamming>());
      break;
    case Window::kOptimalHamming:
      pred(WindowEquation<float, Window::kOptimalHamming>());
      break;
    case Window::kBlackman:
      pred(WindowEquation<float, Window::kBlackman>());
      break;
    case Window::kCosine: pred(WindowEquation<float, Window::kCosine>()); break;
    case Window::kKaiser:
      pred(WindowEquation<float, Window::kKaiser>(options.kaiser_beta));
      break;
    default: Unreachable(); break;
  }
}

// Check that the command line options are valid.
//
// Returns true if the options are valid and can be used.
// Reports error and returns false otherwise.
auto CheckCLIOptionsValidOrReport(const CLIOptions& cli_options) -> bool {
  if (holds_alternative<LowpassOptions>(cli_options.filter_options)) {
    const auto& options = get<LowpassOptions>(cli_options.filter_options);
    if (options.num_taps <= 0) {
      cerr << "Error: num_taps must be a positive number" << endl;
      return false;
    }
    if (options.sample_rate < 2) {
      cerr << "Error: sample_rate must be at least 2" << endl;
      return false;
    }
    if (options.cutoff_frequency <= 0) {
      cerr << "Error: Cutoff frequency needs to be positive" << endl;
      return false;
    }
    if (options.cutoff_frequency > options.sample_rate / 2) {
      cerr << "Error: Nyquist requirement violated for cutoff frequency"
           << endl;
      return false;
    }
  } else if (holds_alternative<BandpassOptions>(cli_options.filter_options)) {
    const auto& options = get<BandpassOptions>(cli_options.filter_options);
    if (options.num_taps <= 0 || (options.num_taps & 1) == 0) {
      cerr << "Error: num_taps must be a positive odd number" << endl;
      return false;
    }
    if (options.sample_rate < 2) {
      cerr << "Error: sample_rate must be at least 2" << endl;
      return false;
    }
    if (options.cutoff_frequency_start > options.sample_rate / 2) {
      cerr << "Error: Nyquist requirement violated for start cutoff frequency"
           << endl;
      return false;
    }
    if (options.cutoff_frequency_end > options.sample_rate / 2) {
      cerr << "Error: Nyquist requirement violated for end cutoff frequency"
           << endl;
      return false;
    }
    if (options.cutoff_frequency_start <= 0 ||
        options.cutoff_frequency_end <= 0 ||
        options.cutoff_frequency_start >= options.cutoff_frequency_end) {
      cerr << "Error: Cutoff frequencies need to be positive, and that the "
              "start frequency be lower than the end frequency"
           << endl;
      return false;
    }
  }
  return true;
}

void PrintFilter(const std::span<float> filter) {
  for (const float f : filter) {
    cout << f << " ";
  }
  cout << endl;
}

auto Main(int argc, char** argv) -> int {
  // Parse command line argument and validate them.
  const CLIOptions cli_options = ParseCLIAndGetOptions(argc, argv);
  if (!CheckCLIOptionsValidOrReport(cli_options)) {
    return EXIT_FAILURE;
  }

  if (holds_alternative<LowpassOptions>(cli_options.filter_options)) {
    const auto& options = get<LowpassOptions>(cli_options.filter_options);
    std::vector<float> filter(options.num_taps);
    InvokeWthWindowEquation(
        options.window_options, [&](const auto& window_equation) {
          DesignLowPassFilter<float>(filter,
                                     window_equation,
                                     options.cutoff_frequency,
                                     options.sample_rate);
        });
    PrintFilter(filter);
  } else if (holds_alternative<BandpassOptions>(cli_options.filter_options)) {
    const auto& options = get<BandpassOptions>(cli_options.filter_options);
    std::vector<float> filter(options.num_taps);
    InvokeWthWindowEquation(
        options.window_options, [&](const auto& window_equation) {
          DesignBandPassFilter<float>(filter,
                                      window_equation,
                                      options.cutoff_frequency_start,
                                      options.cutoff_frequency_end,
                                      options.sample_rate);
        });
    PrintFilter(filter);
  } else {
    Unreachable();
  }

  return EXIT_SUCCESS;
}

}  // namespace
}  // namespace radio_core::signal

auto main(int argc, char** argv) -> int {
  return radio_core::signal::Main(argc, argv);
}
