#pragma once
#include "JsonRepository.h"
#include "Sample.h"

// ============================================================
//  SampleRepository  -  시료 전용 저장소
// ============================================================
class SampleRepository : public JsonRepository<Sample> {
public:
    explicit SampleRepository(const std::string& filePath = "samples.json")
        : JsonRepository<Sample>(
            filePath,
            [](const Sample& s) { return s.sampleId; },
            Sample::fromJson,
            [](const Sample& s) { return s.toJson(); }
          )
    {}

    // 도메인 특화 조회: 재고가 threshold 이하인 시료 목록
    std::vector<Sample> getLowStock(int threshold) const {
        std::vector<Sample> result;
        for (const auto& s : getAll())
            if (s.currentStock <= threshold) result.push_back(s);
        return result;
    }
};
