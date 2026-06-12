#pragma once
#include "json.hpp"
#include <string>

// ============================================================
//  시료(Sample) 도메인 모델
// ============================================================
struct Sample {
    std::string sampleId;           // 고유 키 (e.g. "S001")
    std::string sampleName;         // 시료명 (e.g. "알파시료")
    double      avgProductionTime;  // 평균 생산 시간 (시간)
    int         currentStock;       // 현재 재고 수량
    double      yield;              // 수율 (%)

    // JSON -> Sample
    static Sample fromJson(const JsonValue& j) {
        return Sample{
            j["sampleId"].getString(),
            j["sampleName"].getString(),
            j["avgProductionTime"].getDouble(),
            int(j["currentStock"].getInt()),
            j["yield"].getDouble()
        };
    }

    // Sample -> JSON
    JsonValue toJson() const {
        JsonValue::Object obj;
        obj["sampleId"]          = JsonValue(sampleId);
        obj["sampleName"]        = JsonValue(sampleName);
        obj["avgProductionTime"] = JsonValue(avgProductionTime);
        obj["currentStock"]      = JsonValue(int64_t(currentStock));
        obj["yield"]             = JsonValue(yield);
        return JsonValue(std::move(obj));
    }

    void print() const {
        printf("  [%s] %s | 재고: %d | 수율: %.1f%% | 평균생산시간: %.1fh\n",
               sampleId.c_str(), sampleName.c_str(),
               currentStock, yield, avgProductionTime);
    }
};
