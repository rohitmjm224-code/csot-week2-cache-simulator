

#include "cache_sim.hpp"

#include <array>
#include <cstdint>

namespace
{

    struct Line
    {
        std::uint64_t tag = 0;
        bool valid = false;
        bool dirty = false;
        std::uint8_t lru = 0;
    };

    class CacheSimImpl final : public csot::CacheSim
    {
    private:
        static constexpr int L1_SETS = 64;
        static constexpr int L1_WAYS = 8;

        static constexpr int L2_SETS = 512;
        static constexpr int L2_WAYS = 8;

        std::array<std::array<Line, L1_WAYS>, L1_SETS> l1{};
        std::array<std::array<Line, L2_WAYS>, L2_SETS> l2{};

        int find_l1(int set, std::uint64_t tag)
        {
            for (int way = 0; way < L1_WAYS; ++way)
            {
                if (l1[set][way].valid &&
                    l1[set][way].tag == tag)
                {
                    return way;
                }
            }

            return -1;
        }

        int find_l2(int set, std::uint64_t tag)
        {
            for (int way = 0; way < L2_WAYS; ++way)
            {
                if (l2[set][way].valid &&
                    l2[set][way].tag == tag)
                {
                    return way;
                }
            }

            return -1;
        }

        int victim_l1(int set)
        {
            for (int way = 0; way < L1_WAYS; ++way)
            {
                if (!l1[set][way].valid)
                    return way;
            }

            int victim = 0;

            for (int way = 1; way < L1_WAYS; ++way)
            {
                if (l1[set][way].lru >
                    l1[set][victim].lru)
                {
                    victim = way;
                }
            }

            return victim;
        }

        int victim_l2(int set)
        {
            for (int way = 0; way < L2_WAYS; ++way)
            {
                if (!l2[set][way].valid)
                    return way;
            }

            int victim = 0;

            for (int way = 1; way < L2_WAYS; ++way)
            {
                if (l2[set][way].lru >
                    l2[set][victim].lru)
                {
                    victim = way;
                }
            }

            return victim;
        }
        void touch_l1(int set, int way)
        {
            std::uint8_t old_lru = l1[set][way].lru;

            for (int w = 0; w < L1_WAYS; ++w)
            {
                if (l1[set][w].valid &&
                    l1[set][w].lru < old_lru)
                {
                    ++l1[set][w].lru;
                }
            }

            l1[set][way].lru = 0;
        }

        void touch_l2(int set, int way)
        {
            std::uint8_t old_lru = l2[set][way].lru;

            for (int w = 0; w < L2_WAYS; ++w)
            {
                if (l2[set][w].valid &&
                    l2[set][w].lru < old_lru)
                {
                    ++l2[set][w].lru;
                }
            }

            l2[set][way].lru = 0;
        }
        void writeback_l1_victim(std::uint64_t victim_tag,
                                 std::uint64_t l1_set,
                                 csot::CacheStats &stats)
        {
            const std::uint64_t victim_block =
                (victim_tag << 6) | l1_set;

            const std::uint64_t l2_set = victim_block & 511;
            const std::uint64_t l2_tag = victim_block >> 9;

            int way = find_l2(l2_set, l2_tag);

            if (way != -1)
            {
                l2[l2_set][way].dirty = true;
                return;
            }

            int victim = victim_l2(l2_set);

            if (l2[l2_set][victim].valid &&
                l2[l2_set][victim].dirty)
            {
                ++stats.dirty_writebacks;
            }

            l2[l2_set][victim].valid = true;
            l2[l2_set][victim].dirty = true;
            l2[l2_set][victim].tag = l2_tag;
            l2[l2_set][victim].lru = 7;

            touch_l2(l2_set, victim);
        }

    public:
        void on_init() override
        {

            for (auto &set : l1)
            {
                for (int way = 0; way < L1_WAYS; ++way)
                {
                    set[way].lru = way;
                }
            }

            for (auto &set : l2)
            {
                for (int way = 0; way < L2_WAYS; ++way)
                {
                    set[way].lru = way;
                }
            }
        }

        csot::CacheStats run(const csot::MemAccess *acc,
                             std::size_t n) override
        {

            csot::CacheStats stats{};

            for (std::size_t i = 0; i < n; ++i)
            {

                const auto addr = acc[i].address;

                if (acc[i].is_write)
                    ++stats.writes;
                else
                    ++stats.reads;

                const std::uint64_t block = addr >> 6;

                const std::uint64_t l1_set = block & 63;
                const std::uint64_t l1_tag = block >> 6;

                int l1_way = find_l1(l1_set, l1_tag);

                bool l1_hit = (l1_way != -1);

                if (l1_hit)
                {
                    ++stats.l1_hits;

                    touch_l1(l1_set, l1_way);

                    if (acc[i].is_write)
                        l1[l1_set][l1_way].dirty = true;
                }
                else
                {
                    ++stats.l1_misses;

                    const std::uint64_t l2_set = block & 511;
                    const std::uint64_t l2_tag = block >> 9;

                    int l2_way = find_l2(l2_set, l2_tag);

                    bool l2_hit = (l2_way != -1);

                    if (l2_hit)
                    {
                        ++stats.l2_hits;
                        touch_l2(l2_set, l2_way);
                    }
                    else
                    {
                        ++stats.l2_misses;

                        // Insert block into L2
                        bool inserted_l2 = false;

                        for (auto &line : l2[l2_set])
                        {
                            if (!line.valid)
                            {
                                line.valid = true;
                                line.tag = l2_tag;
                                line.dirty = false;
                                line.lru = 7;

                                int way = &line - &l2[l2_set][0];
                                touch_l2(l2_set, way);

                                inserted_l2 = true;
                                break;
                            }
                        }

                        if (!inserted_l2)
                        {
                            int victim = victim_l2(l2_set);

                            if (l2[l2_set][victim].valid &&
                                l2[l2_set][victim].dirty)
                            {
                                ++stats.dirty_writebacks;
                            }

                            l2[l2_set][victim].valid = true;
                            l2[l2_set][victim].tag = l2_tag;
                            l2[l2_set][victim].dirty = false;
                            l2[l2_set][victim].lru = 7;

                            touch_l2(l2_set, victim);
                        }
                    }

                    // Insert block into L1
                    bool inserted = false;

                    for (auto &line : l1[l1_set])
                    {
                        if (!line.valid)
                        {
                            line.valid = true;
                            line.tag = l1_tag;
                            line.dirty = acc[i].is_write;
                            line.lru = 7;

                            int way = &line - &l1[l1_set][0];
                            touch_l1(l1_set, way);

                            inserted = true;
                            break;
                        }
                    }

                    if (!inserted)
                    {
                        int victim = victim_l1(l1_set);

                        if (l1[l1_set][victim].valid &&
                            l1[l1_set][victim].dirty)
                        {
                            writeback_l1_victim(
                                l1[l1_set][victim].tag,
                                l1_set,
                                stats);
                        }
                        l1[l1_set][victim].valid = true;
                        l1[l1_set][victim].tag = l1_tag;
                        l1[l1_set][victim].dirty = acc[i].is_write;
                        l1[l1_set][victim].lru = 7;

                        touch_l1(l1_set, victim);
                    }

                    // Insert block into L2
                    
                }
            }

            return stats;
        }
    };

}

extern "C" csot::CacheSim *create_cache_sim()
{
    return new CacheSimImpl();
}