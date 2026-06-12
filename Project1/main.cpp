#include <cstdio>
#include <string>
#include "SampleRepository.h"
#include "OrderRepository.h"

#ifdef _WIN32
#include <windows.h>
#endif

static void setUtf8Console() {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
#endif
}

static void printLine(const char* title) {
    printf("\n========== %s ==========\n", title);
}

// O003 상태 싸이클: Pending -> Processing -> Completed -> Pending -> ...
static std::string nextStatus(const std::string& cur) {
    if (cur == "Pending")    return "Processing";
    if (cur == "Processing") return "Completed";
    return "Pending";
}

// ============================================================
//  영속성 검증 시나리오
//
//  실행마다:
//  1. 파일에서 로드한 현재 상태를 출력
//  2. S003/O003이 없으면 처음 한 번만 CREATE
//  3. S001 재고 +10 누적 UPDATE (파일에서 읽은 값 기반)
//  4. O001 상태를 싸이클로 UPDATE
//  5. O003 상태를 싸이클로 UPDATE (존재하는 경우)
//  6. 저장 후 최종 상태 출력
//
//  → CREATE는 첫 실행만 / UPDATE는 매 실행 누적 → 파일이 상태를 기억하면 값이 쌓임
// ============================================================
int main() {
    setUtf8Console();

    SampleRepository sampleRepo("samples.json");
    OrderRepository  orderRepo("orders.json");

    // ━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━
    //  STEP 1. 파일에서 로드된 현재 상태 출력
    // ━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━
    printLine("STEP 1. 파일에서 로드된 현재 상태");
    printf("[ 시료 (%zu건) ]\n", sampleRepo.size());
    for (const auto& s : sampleRepo.getAll()) s.print();
    printf("[ 주문 (%zu건) ]\n", orderRepo.size());
    for (const auto& o : orderRepo.getAll()) o.print();

    // ━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━
    //  STEP 2. CREATE - 없을 때만 추가 (첫 실행만 동작)
    // ━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━
    printLine("STEP 2. CREATE (없을 때만)");

    if (!sampleRepo.contains("S003")) {
        sampleRepo.add({ "S003", "감마시료", 60.0, 80, 91.5 });
        printf("  S003 신규 추가 -> 파일 저장 완료\n");
    } else {
        printf("  S003 이미 존재 (이전 실행에서 저장된 데이터)\n");
    }

    if (!orderRepo.contains("O003")) {
        orderRepo.add({ "O003", "강감찬", "S003", 5, "Pending" });
        printf("  O003 신규 추가 -> 파일 저장 완료\n");
    } else {
        printf("  O003 이미 존재 (이전 실행에서 저장된 데이터)\n");
    }

    // ━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━
    //  STEP 3. UPDATE - 파일에서 읽은 값 기반으로 누적
    // ━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━
    printLine("STEP 3. UPDATE (파일 값 기반 누적)");

    // S001 재고 +10 (실행마다 누적)
    if (auto s = sampleRepo.get("S001")) {
        int before = s->currentStock;
        s->currentStock += 10;
        sampleRepo.update("S001", *s);
        printf("  S001 재고: %d -> %d (파일 저장)\n", before, s->currentStock);
    }

    // O001 상태 싸이클 (Pending->Processing->Completed->Pending->...)
    if (auto o = orderRepo.get("O001")) {
        std::string before = o->status;
        o->status = nextStatus(o->status);
        orderRepo.update("O001", *o);
        printf("  O001 상태: %s -> %s (파일 저장)\n", before.c_str(), o->status.c_str());
    }

    // O003 상태 싸이클 (존재하는 경우)
    if (auto o = orderRepo.get("O003")) {
        std::string before = o->status;
        o->status = nextStatus(o->status);
        orderRepo.update("O003", *o);
        printf("  O003 상태: %s -> %s (파일 저장)\n", before.c_str(), o->status.c_str());
    }

    // ━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━
    //  STEP 4. DELETE - 3회차부터 O003 완료 주문 삭제
    //          (Completed 도달 시 1번만 삭제 → 이후엔 없는 상태 유지)
    // ━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━
    printLine("STEP 4. DELETE (Completed 도달 시)");
    if (auto o = orderRepo.get("O003")) {
        if (o->status == "Completed") {
            orderRepo.remove("O003");
            printf("  O003 완료 처리 후 삭제 -> 파일 저장\n");
        } else {
            printf("  O003 상태 '%s' - 아직 삭제 대상 아님\n", o->status.c_str());
        }
    } else {
        printf("  O003 없음 (이미 삭제됨)\n");
    }

    // ━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━
    //  STEP 5. 최종 상태 출력 + JSON 파일 내용 표시
    // ━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━
    printLine("STEP 5. 저장 후 최종 상태");
    printf("[ 시료 (%zu건) ]\n", sampleRepo.size());
    for (const auto& s : sampleRepo.getAll()) s.print();
    printf("[ 주문 (%zu건) ]\n", orderRepo.size());
    for (const auto& o : orderRepo.getAll()) o.print();

    printf("\n[완료] 위 상태가 JSON 파일에 저장되었습니다. 다음 실행 시 그대로 로드됩니다.\n");
    return 0;
}
