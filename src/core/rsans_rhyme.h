#ifndef INCLUDED_RSANS_RHYME
#define INCLUDED_RSANS_RHYME

#include <string>
#include <unordered_map>
#include <vector>

class CMUDict {
  private:
    std::unordered_map<std::string, std::vector<std::string>> d_entries;
  public:
    std::vector<std::string> getPhonemes(const std::string& word) const;
    static std::vector<std::string> extractRhymeTail(const std::vector<std::string>& phonemes);
    static std::vector<std::string> extractVowels(const std::vector<std::string>& phonemes);
    static std::vector<std::string> extractConsonants(const std::vector<std::string>& phonemes);
    
    static bool isVowel(const std::string& phoneme);
    // Loads a CMUdict-format file. Throws std::runtime_error if the path is
    // empty, the file cannot be opened, or it contains no pronunciations.
    CMUDict(const std::string& dictPath);
};

// Union-Find for merging rhyme groups
class RhymeGrouper {
  private:
    std::unordered_map<int, int> parent_;
    std::unordered_map<int, int> rank_;
  public:
    int find(int x);
    void unite(int x, int y);
};

class ProjectData;

// Groups rhyming tokens using the project's CMUdict file, replacing any groups
// the tokens already had. Throws
// std::runtime_error if the dictionary cannot be loaded (see CMUDict).
ProjectData detectRhymes(const ProjectData& project);

#endif
