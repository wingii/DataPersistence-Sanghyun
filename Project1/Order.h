#pragma once
#include "json.hpp"
#include <string>

// ============================================================
//  주문(Order) 도메인 모델
// ============================================================
struct Order {
    std::string orderId;       // 고유 키 (e.g. "O001")
    std::string customerName;  // 고객명
    std::string sampleId;      // 참조 시료 ID
    int         quantity;      // 주문 수량
    std::string status;        // 상태: Pending / Processing / Completed

    // JSON -> Order
    static Order fromJson(const JsonValue& j) {
        return Order{
            j["orderId"].getString(),
            j["customerName"].getString(),
            j["sampleId"].getString(),
            int(j["quantity"].getInt()),
            j["status"].getString()
        };
    }

    // Order -> JSON
    JsonValue toJson() const {
        JsonValue::Object obj;
        obj["orderId"]      = JsonValue(orderId);
        obj["customerName"] = JsonValue(customerName);
        obj["sampleId"]     = JsonValue(sampleId);
        obj["quantity"]     = JsonValue(int64_t(quantity));
        obj["status"]       = JsonValue(status);
        return JsonValue(std::move(obj));
    }

    void print() const {
        printf("  [%s] %s | 시료: %s | 수량: %d | 상태: %s\n",
               orderId.c_str(), customerName.c_str(),
               sampleId.c_str(), quantity, status.c_str());
    }
};
