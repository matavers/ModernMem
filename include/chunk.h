#ifndef __H__CHUNK_H__
#define __H__CHUNK_H__

#include <vector>
#include <memory>

template <class PoolType>
class MemPool;

template <typename T>
class chunk
{
private:
    // 链表指针
    std::shared_ptr<chunk<T>> _front;
    std::shared_ptr<chunk<T>> _back;

private:
    // 数据块
    std::shared_ptr<T> _data_block;
    static const std::size_t _chunk_size = 64;
    constexpr static std::size_t _size_of_one = sizeof(T);

private:
    friend class MemPool<T>;
    chunk();
    inline std::shared_ptr<T> _get_FP();
    inline std::shared_ptr<T> _get_BP();
    inline void _set_FP(std::shared_ptr<T> ptr = nullptr);
    inline void _set_BP(std::shared_ptr<T> ptr = nullptr);
    inline std::size_t _get_chunk_reference_num();

private:
    /**
     * @brief 给出数据部分的控制权（智能指针的vector数组形式）,可用来复制指针。
     * @return std::vector<std::shared_ptr<T>>
     */
    std::vector<std::shared_ptr<T>> acquire_pArray();

private:
    // 不允许复制与移动，析构函数编译器生成即可
    chunk(chunk<T> &) = delete;
    chunk(chunk<T> &&) = delete;
    chunk<T> &operator=(const chunk<T> &) = delete;
    chunk<T> &operator=(chunk<T> &&) = delete;
    ~chunk() = default;
};

#endif //__H__CHUNK_H__