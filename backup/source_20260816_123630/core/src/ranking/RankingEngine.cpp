#include "southwind/ranking/RankingEngine.h"

#include <algorithm>

namespace sw::ranking {

void RankingEngine::Rank(std::vector<Candidate>& candidates) {
  std::stable_sort(candidates.begin(), candidates.end(),
                   [](const Candidate& a, const Candidate& b) {
                     return a.frequency > b.frequency;
                   });
}

}  // namespace sw::ranking
