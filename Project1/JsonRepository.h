#pragma once
#include "json.hpp"
#include <map>
#include <vector>
#include <string>
#include <functional>
#include <optional>
#include <fstream>
#include <iostream>
#include <stdexcept>

// ============================================================
//  JsonRepository<T>  -  JSON 파일 기반 범용 CRUD 저장소
//
//  - 생성 시 JSON 파일을 읽어 메모리(std::map)에 로드
//  - add / update / remove 호출 시 즉시 파일에 저장
//  - T 타입은 아래 두 가지를 제공해야 함:
//      static T  T::fromJson(const JsonValue&)
//      JsonValue T::toJson() const
// ============================================================
template<typename T>
class JsonRepository {
public:
    using KeyFn    = std::function<std::string(const T&)>;
    using FromJson = std::function<T(const JsonValue&)>;
    using ToJson   = std::function<JsonValue(const T&)>;

    JsonRepository(std::string filePath, KeyFn keyFn,
                   FromJson fromJson, ToJson toJson)
        : m_path(std::move(filePath))
        , m_keyFn(std::move(keyFn))
        , m_fromJson(std::move(fromJson))
        , m_toJson(std::move(toJson))
    {
        loadFromFile();
    }

    // ── CREATE ──────────────────────────────────────────────
    // 성공: true / 이미 동일 키 존재: false
    bool add(const T& item) {
        std::string key = m_keyFn(item);
        if (m_store.count(key)) {
            std::cerr << "[Repository] 이미 존재하는 키: " << key << '\n';
            return false;
        }
        m_store[key] = item;
        return saveToFile();
    }

    // ── READ (단건) ─────────────────────────────────────────
    std::optional<T> get(const std::string& key) const {
        auto it = m_store.find(key);
        if (it == m_store.end()) return std::nullopt;
        return it->second;
    }

    // ── READ (전체) ─────────────────────────────────────────
    std::vector<T> getAll() const {
        std::vector<T> result;
        result.reserve(m_store.size());
        for (const auto& [k, v] : m_store)
            result.push_back(v);
        return result;
    }

    // ── UPDATE ──────────────────────────────────────────────
    // 성공: true / 키 없음: false
    bool update(const std::string& key, const T& item) {
        if (!m_store.count(key)) {
            std::cerr << "[Repository] 존재하지 않는 키: " << key << '\n';
            return false;
        }
        m_store[key] = item;
        return saveToFile();
    }

    // ── DELETE ──────────────────────────────────────────────
    // 성공: true / 키 없음: false
    bool remove(const std::string& key) {
        if (!m_store.erase(key)) {
            std::cerr << "[Repository] 삭제할 키 없음: " << key << '\n';
            return false;
        }
        return saveToFile();
    }

    // ── 유틸 ───────────────────────────────────────────────
    bool   contains(const std::string& key) const { return m_store.count(key) > 0; }
    size_t size()    const { return m_store.size(); }
    bool   empty()   const { return m_store.empty(); }

protected:
    virtual ~JsonRepository() = default;

private:
    // 파일 -> 메모리
    void loadFromFile() {
        JsonValue root = parseJsonFile(m_path);
        if (!root.isArray()) {
            std::cerr << "[Repository] 경고: JSON 루트가 배열이 아닙니다 (" << m_path << ")\n";
            return;
        }
        m_store.clear();
        for (const auto& elem : root.getArray()) {
            try {
                T item = m_fromJson(elem);
                m_store[m_keyFn(item)] = std::move(item);
            } catch (const std::exception& e) {
                std::cerr << "[Repository] 레코드 파싱 실패: " << e.what() << '\n';
            }
        }
        std::cout << "[Repository] " << m_path << " -> "
                  << m_store.size() << "건 로드\n";
    }

    // 메모리 -> 파일 (즉시 저장)
    bool saveToFile() const {
        JsonValue::Array arr;
        arr.reserve(m_store.size());
        for (const auto& [k, v] : m_store)
            arr.push_back(m_toJson(v));

        std::ofstream f(m_path, std::ios::trunc);
        if (!f) {
            std::cerr << "[Repository] 파일 쓰기 실패: " << m_path << '\n';
            return false;
        }
        f << toJsonString(JsonValue(std::move(arr)));
        return true;
    }

    std::string              m_path;
    KeyFn                    m_keyFn;
    FromJson                 m_fromJson;
    ToJson                   m_toJson;
    std::map<std::string, T> m_store;  // 메모리 내 캐시 (키 순 정렬)
};
