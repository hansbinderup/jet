#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <string>
#include <microjet/microjet.hpp>

std::string read_file(const char* path) {   // on a device, rules arrive over the air
    std::ifstream file{path};
    std::stringstream text;
    text << file.rdbuf();
    return text.str();
}

// A pool is any type with allocate and deallocate: no base class, no virtual functions.
// On a device it wraps a k_heap, a FreeRTOS heap or TLSF; here, malloc with a byte count.
struct Pool {
    std::size_t in_use = 0;
    void* allocate(std::size_t size) {
        auto* block = static_cast<std::size_t*>(std::malloc(size + 16));
        if (!block) return nullptr;   // micro-jet reports MICROJET_ERR_NO_MEMORY
        *block = size;
        in_use += size;
        return reinterpret_cast<unsigned char*>(block) + 16;
    }
    void deallocate(void* ptr) {
        auto* block = reinterpret_cast<std::size_t*>(static_cast<unsigned char*>(ptr) - 16);
        in_use -= *block;
        std::free(block);
    }
};

using Rules = microjet::Program<Pool>;

int main() {
    Pool pool;
    {
        // Each rule holds exactly its own size from the pool.
        Rules shipping = Rules::parse(read_file("shipping.jet.json"), pool);
        Rules split = Rules::parse(read_file("split.jet.json"), pool);

        // Runs take chunks from the same pool, and any number can exist at once.
        microjet::Run order(shipping), bill(split);
        char out[128];
        order.set_json(R"({"country": "SE", "orders": [{"price": 120.5, "qty": 2}, {"price": 30, "qty": 1}]})");
        order.eval();
        order.outputs_json(out);
        std::puts(out);   // {"fee":39,"total":271}

        bill.set("bill", 100);
        bill.set("people", 4);
        bill.eval();
        bill.outputs_json(out);
        std::puts(out);   // {"share":25}
    }   // runs and rules give their memory back here

    std::printf("pool: %zu bytes in use\n", pool.in_use);   // pool: 0 bytes in use
}
