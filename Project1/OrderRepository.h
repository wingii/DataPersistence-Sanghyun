#pragma once
#include "JsonRepository.h"
#include "Order.h"

// ============================================================
//  OrderRepository  -  주문 전용 저장소
// ============================================================
class OrderRepository : public JsonRepository<Order> {
public:
    explicit OrderRepository(const std::string& filePath = "orders.json")
        : JsonRepository<Order>(
            filePath,
            [](const Order& o) { return o.orderId; },
            Order::fromJson,
            [](const Order& o) { return o.toJson(); }
          )
    {}

    // 도메인 특화 조회: 특정 상태의 주문 목록
    std::vector<Order> getByStatus(const std::string& status) const {
        std::vector<Order> result;
        for (const auto& o : getAll())
            if (o.status == status) result.push_back(o);
        return result;
    }

    // 도메인 특화 조회: 특정 시료 ID의 주문 목록
    std::vector<Order> getBySampleId(const std::string& sampleId) const {
        std::vector<Order> result;
        for (const auto& o : getAll())
            if (o.sampleId == sampleId) result.push_back(o);
        return result;
    }
};
