#ifndef __H__POOL_H__
#define __H__pool_H__

#include "chunk.h"
#include <vector>
#include <memory>
#include <stack>
#include <thread>
#include <concepts>
#include <chrono>
#include <iterator>

template <class PoolType>
class MemPool
{
public:
    // 构造
    MemPool();
    MemPool(std::size_t initial_size);
    /**
     * @brief 接受一个任意的容器，内部类型为PoolType，用容器内的元素创建池子
     * @param array 容器
     */
    template <class... ArrayParams, template <class...> class Array = std::vector>
        requires std::ranges::input_range<Array<PoolType, ArrayParams...>>
    MemPool(Array<PoolType, ArrayParams...> &array);
    /**
     * @brief 接受一个任意的容器，内部类型为PoolType，用容器内的元素创建池子
     * @param array 容器
     * @param initial_size 初始大小
     */
    template <class... ArrayParams, template <class...> class Array = std::vector>
        requires std::ranges::input_range<Array<PoolType, ArrayParams...>>
    MemPool(Array<PoolType, ArrayParams...> &array, std::size_t initial_size);

    // 禁止复制和移动构造
    MemPool(const MemPool &) = delete;
    MemPool &operator=(const MemPool &) = delete;
    MemPool(MemPool &&other) = delete;
    MemPool &operator=(MemPool &&other) = delete;
    // 析构函数，通过RALL管理资源，不需要定义析构函数
    ~MemPool() = default;

private:
    // 主池的数据部分
    // 简化的链表
    struct chunk_p_list{
        std::shared_ptr<chunk<PoolType>> head;
        std::shared_ptr<chunk<PoolType>> tail;
        std::size_t list_size;

        chunk_p_list():head(nullptr),tail(nullptr),list_size(0){}
        chunk_p_list(std::shared_ptr<chunk<PoolType>> head,std::shared_ptr<chunk<PoolType>> tail,std::size_t list_size):head(head),tail(tail),list_size(list_size){}
        ~chunk_p_list()=default;
        /**
         * @brief 移除一个chunk
         * @param chunk 要移除的chunk的指针
         * @note 这个函数没有设置指针为nullptr，因为chunk的指针会被其他地方使用
         * */
        void remove_chunk(std::shared_ptr<chunk<PoolType>> chunk);

        void _append(std::shared_ptr<chunk<PoolType>> chunk);
        std::vector<std::shared_ptr<PoolType>> _find_and_remove_free_chunk();
        inline void remove_chunk(std::shared_ptr<chunk<PoolType>> chunk);
    };
    chunk_p_list _chunks_on_use;
    std::size_t _num_chunks_on_use;
    std::stack<chunk<PoolType>> _majorPool;

public:
    // 主池接口
    /**
     * @param initial_size 初始大小
     * @brief 向池子申请一定数量的对象,使用时务必遵守RALL准则，蓄意破坏导致未定义行为，对象池不负责
     * @return 指向申请来的对象的智能指针的vector数组
     * 返回的数组大小大于等于申请量，数组中的对象是连续存储的
     */
    std::vector<std::shared_ptr<PoolType>> acquire(std::size_t obj_num);

private:
    // 次池
    std::vector<std::shared_ptr<PoolType>> _subPool;

public:
    // 次池接口
    /**
     * @brief 申请单个对象
     * @return 指向申请来的对象的智能指针
     * 申请失败时返回nullptr
     */
    std::shared_ptr<PoolType> acquire();

private:
    // 总体管理部分,在“管理线程”上执行；只需要关注最大使用量和最大申请量即可，主动跟踪时保证容量大于最大使用量+最大申请量
    // 被动模式时，不会主动扩容，当容量不够时，会触发扩容操作，扩容操作会根据最大申请量来确定扩容大小；会实现主动缩容；
    // 所有的最大使用量和最大申请量都是在“管理线程”上更新的，其他线程只能读取，不能修改；它们是在一定数量周期内的值。
    std::thread _monitor_thread;
    // 决定监控周期的时间和次数
    std::size_t monitor_cycle_time;
    std::size_t monitor_cycle_count;

    // 监控周期内的使用量数组，实际的数据结构为环形队列
    // 用malloc分配内存，用free释放内存，避免内存泄漏
    // front-back ---back-front---    front-------back
    struct queue{
       std::size_t* usage; //非管理线程维护，管理线程读取
       std::size_t front; //队头指针，队首出队
       std::size_t back; //队尾指针，队尾入队
       const std::size_t size; //队列大小，此队列针对MemPool进行简化
       std::size_t max_value; //管理线程维护和读取，非管理线程不会使用
       std::size_t max_value_index; //最大值的索引，管理线程维护和读取，非管理线程不会使用

       queue(std::size_t size);
       ~queue();
       void push(std::size_t value);
       inline void push_and_pop(std::size_t value);
    };
    queue _usage_queue;
    queue _apply_amount_queue;
    bool need_emergency_expand;

    /**
     * @brief 初始化监控线程，分配内存给使用量数组和申请量数组
     * 在构造函数中调用     
     */
    void initialize_monitor();

    /**
     * @brief 监控池子的状态，根据需要触发扩容操作
     */
    void monitor();

private:
    // 未来引入SOA、和连续内存分配
};

#endif //__H_POOL_H__