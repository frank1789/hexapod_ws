/**
 * @file fixture.h
 * @brief The recorded frames, which the tests of the viewer read too.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef HEXAPOD_GATEWAY_TEST_FIXTURE_H_
#define HEXAPOD_GATEWAY_TEST_FIXTURE_H_

#include <gtest/gtest.h>

#include <fstream>
#include <iterator>
#include <string>
#include <vector>

namespace hexapod::gateway::test {

inline std::string Fixture(const std::string& t_name) {
  std::ifstream file(std::string(FIXTURES) + "/" + t_name, std::ios::binary);
  EXPECT_TRUE(file) << t_name;
  std::string bytes{std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
  // The text ones end like every text file here; the frame does not.
  if (t_name.ends_with(".json")) {
    bytes.pop_back();
  }
  return bytes;
}

/** @brief The frames of a file that holds one a line. */
inline std::vector<std::string> FixtureLines(const std::string& t_name) {
  std::ifstream file(std::string(FIXTURES) + "/" + t_name);
  EXPECT_TRUE(file) << t_name;
  std::vector<std::string> lines;
  for (std::string line; std::getline(file, line);) {
    lines.push_back(line);
  }
  return lines;
}

}  // namespace hexapod::gateway::test

#endif  // HEXAPOD_GATEWAY_TEST_FIXTURE_H_
