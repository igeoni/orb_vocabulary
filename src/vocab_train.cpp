// Train a DBoW2 ORB vocabulary from images.
//   vocab_train extract OUT.desc IMAGE_LIST.txt
//   vocab_train train OUT.bin K L MAX_PER_INPUT INPUT.desc...   (MAX_PER_INPUT 0: smallest input)
// Features: up to 400 FAST corners (threshold 20, non-max suppression, 15 px apart, strongest
// first) on images scaled to at most 640 px wide, each described by ORB at scales 1/1.3, 1, 1.3.
// Use the same settings in the SLAM frontend that loads the vocabulary.

#include <algorithm>
#include <fstream>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <stdexcept>
#include <string>
#include <vector>

#include <opencv2/features2d.hpp>
#include <opencv2/imgcodecs.hpp>
#include <opencv2/imgproc.hpp>

#include "DBoW2/FORB.h"
#include "DBoW2/TemplatedVocabulary.h"
#include "DUtils/Random.h"

namespace
{
using Vocabulary = DBoW2::TemplatedVocabulary<DBoW2::FORB::TDescriptor, DBoW2::FORB>;
using Clock = std::chrono::steady_clock;
double since(Clock::time_point t) {return std::chrono::duration<double>(Clock::now() - t).count();}

// Greedy strongest-first FAST corners kept at least kMinDistance apart.
std::vector<cv::Point2f> detect(const cv::Mat & gray)
{
  constexpr int kMaxFeatures = 400;
  constexpr float kMinDistance = 15.0F;
  std::vector<cv::KeyPoint> keypoints;
  cv::FastFeatureDetector::create(20, true)->detect(gray, keypoints);
  std::sort(keypoints.begin(), keypoints.end(), [](const auto & a, const auto & b) {return a.response > b.response;});
  std::vector<cv::Point2f> accepted;
  for (const auto & kp : keypoints) {
    if (static_cast<int>(accepted.size()) >= kMaxFeatures) {break;}
    bool too_close = false;
    for (const auto & p : accepted) {too_close = too_close || cv::norm(p - kp.pt) < kMinDistance;}
    if (!too_close) {accepted.push_back(kp.pt);}
  }
  return accepted;
}

// ORB at three image scales around each corner; points too close to the border are dropped by ORB.
std::vector<uint8_t> describe(const cv::Mat & gray, const std::vector<cv::Point2f> & points)
{
  constexpr int kPatch = 31;
  constexpr double kScaleFactor = 1.3;
  // Only compute() is used, so nfeatures/scaleFactor/nlevels do not matter; edgeThreshold and
  // patchSize set the sampling patch.
  const auto orb = cv::ORB::create(500, 1.2F, 1, kPatch, 0, 2, cv::ORB::HARRIS_SCORE, kPatch);
  std::vector<uint8_t> rows;
  for (int level = -1; level <= 1; ++level) {
    const double scale = std::pow(kScaleFactor, level);
    cv::Mat scaled = gray;
    if (level != 0) {cv::resize(gray, scaled, cv::Size(), scale, scale, cv::INTER_LINEAR);}
    std::vector<cv::KeyPoint> keypoints;
    for (const auto & p : points) {
      const cv::Point2f q(p.x * static_cast<float>(scale), p.y * static_cast<float>(scale));
      if (q.x < 0.0F || q.y < 0.0F || q.x >= scaled.cols || q.y >= scaled.rows) {continue;}
      keypoints.emplace_back(q, static_cast<float>(kPatch));
    }
    if (keypoints.empty()) {continue;}
    cv::Mat descriptors;
    orb->compute(scaled, keypoints, descriptors);
    for (int r = 0; r < descriptors.rows; ++r) {
      rows.insert(rows.end(), descriptors.ptr<uint8_t>(r), descriptors.ptr<uint8_t>(r) + 32);
    }
  }
  return rows;
}

int extract(const std::string & out, const std::string & list)
{
  constexpr int kWidth = 640;  // keeps corner scale comparable across image sources
  std::ifstream paths(list);
  std::ofstream file(out, std::ios::binary);
  size_t images = 0, rows = 0;
  for (std::string path; std::getline(paths, path);) {
    cv::Mat gray = cv::imread(path, cv::IMREAD_GRAYSCALE);
    if (gray.empty()) {continue;}
    if (gray.cols > kWidth) {
      cv::resize(gray, gray, cv::Size(), double(kWidth) / gray.cols, double(kWidth) / gray.cols, cv::INTER_AREA);
    }
    const auto image_rows = describe(gray, detect(gray));
    // Per-image record: IDF weights count images, so image boundaries must survive.
    const uint32_t count = static_cast<uint32_t>(image_rows.size() / 32);
    file.write(reinterpret_cast<const char *>(&count), sizeof(count));
    file.write(reinterpret_cast<const char *>(image_rows.data()), static_cast<std::streamsize>(image_rows.size()));
    rows += count;
    if (++images % 1000 == 0) {std::printf("%zu images, %zu descriptors\n", images, rows);}
  }
  std::printf("%s: images=%zu descriptors=%zu\n", out.c_str(), images, rows);
  return images ? 0 : 1;
}

// One descriptor set per image: DBoW2 derives IDF from how many images contain a word.
std::vector<std::vector<cv::Mat>> read_input(const std::string & path)
{
  std::vector<std::vector<cv::Mat>> images;
  std::ifstream file(path, std::ios::binary);
  if (!file) {throw std::runtime_error("cannot open " + path);}
  for (uint32_t count = 0; file.read(reinterpret_cast<char *>(&count), sizeof(count));) {
    std::vector<cv::Mat> rows(count);
    for (auto & row : rows) {
      row.create(1, 32, CV_8U);
      if (!file.read(reinterpret_cast<char *>(row.data), 32)) {throw std::runtime_error("truncated " + path);}
    }
    if (!rows.empty()) {images.push_back(std::move(rows));}
  }
  return images;
}

int train(const std::string & out, int k, int L, size_t max_per_input, const std::vector<std::string> & inputs)
{
  std::vector<std::vector<cv::Mat>> features;
  size_t descriptors = 0;
  std::mt19937 rng(0);  // fixed seed: reproducible vocabulary
  std::vector<std::vector<std::vector<cv::Mat>>> sources;
  std::vector<size_t> totals;
  for (const auto & path : inputs) {
    sources.push_back(read_input(path));
    totals.push_back(0);
    for (const auto & image : sources.back()) {totals.back() += image.size();}
  }
  if (max_per_input == 0) {max_per_input = *std::min_element(totals.begin(), totals.end());}
  for (size_t i = 0; i < inputs.size(); ++i) {
    const auto & path = inputs[i];
    auto & images = sources[i];
    const size_t total = totals[i];
    // Equal descriptor budget per input so one large source cannot dominate. Every image is kept
    // (image variety drives generality and IDF); each image gives the same random fraction.
    const double keep = total > max_per_input ? double(max_per_input) / total : 1.0;
    size_t used = 0;
    for (auto & image : images) {
      std::shuffle(image.begin(), image.end(), rng);
      image.resize(std::max<size_t>(1, static_cast<size_t>(std::lround(image.size() * keep))));
      used += image.size();
    }
    std::printf("%s: images=%zu descriptors=%zu used_descriptors=%zu (%.0f%% per image)\n",
      path.c_str(), images.size(), total, used, 100.0 * keep);
    features.insert(features.end(), std::make_move_iterator(images.begin()), std::make_move_iterator(images.end()));
    images.clear();
    descriptors += used;
  }
  std::printf("training k=%d L=%d on %zu descriptors from %zu images...\n", k, L, descriptors, features.size());
  const auto t0 = Clock::now();
  Vocabulary vocabulary(k, L, DBoW2::TF_IDF, DBoW2::L1_NORM);
  DUtils::Random::SeedRandOnce(0);  // k-means++ would otherwise seed from the clock
  vocabulary.create(features);
  std::printf("words=%u train=%.1fs\n", vocabulary.size(), since(t0));
  vocabulary.saveToBinaryFile(out);
  Vocabulary check;
  if (!check.loadFromBinaryFile(out) || check.size() != vocabulary.size()) {
    std::fprintf(stderr, "reload of %s failed\n", out.c_str());
    return 1;
  }
  return 0;
}

}  // namespace

int main(int argc, char ** argv)
{
  std::setvbuf(stdout, nullptr, _IOLBF, 0);  // progress must reach logs even if the run dies
  const std::string mode = argc > 1 ? argv[1] : "";
  if (mode == "train" && argc >= 7) {
    return train(argv[2], std::atoi(argv[3]), std::atoi(argv[4]), std::strtoull(argv[5], nullptr, 10),
      std::vector<std::string>(argv + 6, argv + argc));
  }
  if (mode == "extract" && argc == 4) {return extract(argv[2], argv[3]);}
  std::fprintf(stderr, "usage:\n  %s extract OUT.desc IMAGE_LIST.txt\n  %s train OUT.bin K L MAX_PER_INPUT INPUT.desc...\n",
    argv[0], argv[0]);
  return 2;
}
