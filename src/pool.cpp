#include "pool.h"
#include "chunk.h"
#include <vector>
#include <memory>
#include <stdexcept>

template <class PoolType>
MemPool<PoolType>::queue::queue(std::size_t size)
{
    this->size = size;
    this->usage = malloc(sizeof(std::size_t) * size);
    this->front = 0;
    this->back = 0;
    this->max_value = 0;
}

template <class PoolType>
MemPool<PoolType>::queue::~queue()
{
    free(this->usage);
}

/**
 * @brief 入队并出队
 * @param value 要入队的值
 * @note 只能在队列填满时调用这个方法，这样才能保证检测的周期正确
 * @note 需要调用者自己负责判断队列是否已满
*/
template <class PoolType>
MemPool<PoolType>::queue::push_and_pop(std::size_t value)
{
    // 先入队
    this->usage[this->front] = value;
    this->front = (this->front+1)%this->size;
    this->back = (this->back+1)%this->size;
    // 当加入的值大于最大值，更新最大值及其索引，此时front存的数据已经出队，所以最大值的索引为front
    if(value>=this->max_value){
        this->max_value = value;
        this->max_value_index = this->front;
    }else if(this->max_value_index == this->front){// 最大值出队，则遍历寻找新的最大值
        this->max_value=value;
        for(auto i=0;i<this->size;i++){
            if(this->usage[i]>this->max_value){
                this->max_value=this->usage[i];
                this->max_value_index=i;
            }
        }
    }
    return;
}

/**
 * @brief 入队
 * @param value 要入队的值
 * @note 只会在初始阶段调用，此时不会有元素出队，会维护最大值
 * @note 不会检查队列是否填满，违反后果自负
*/
template <class PoolType>
MemPool<PoolType>::queue::push(std::size_t value)
{
    //只会在初始阶段调用，此时不会有元素出队
    this->usage[++this->back] = value;
    if(value>=this->max_value){
        this->max_value = value;
        this->max_value_index = this->back;
    }
}

template <class PoolType>
MemPool<PoolType>::chunk_p_list::_append(std::shared_ptr<chunk<PoolType>> chunk){
    if(head){
        tail->_back=chunk;
        chunk->_front=tail;
        tail=chunk;
        list_size++;
        return;
    }
    else{
        head=chunk;
        tail=chunk;
        list_size=1;
        return;
    }
}

template <class PoolType>
std::vector<std::shared_ptr<PoolType>> MemPool<PoolType>::chunk_p_list::_find_and_remove_free_chunk(){
    if(head){
        std::vector<std::shared_ptr<PoolType>> ret;
        for(auto p=head;p!=tail;p=p->_back){
            if(p->_get_chunk_reference_num() == 1){
                ret.push_back(p);
                this->remove_chunk(p);
            }
        }
        for(auto &i :ret)
        {
            i->_front=nullptr;
            i->_back=nullptr;
        }
        return std::move(ret);
    }
}

template <class PoolType>
MemPool<PoolType>::chunk_p_list::remove_chunk(std::shared_ptr<chunk<PoolType>> chunk){
    if(chunk!=head && chunk!=tail){
        chunk->_front->_back=chunk->_back;
        chunk->_back->_front=chunk->_front;
        list_size--;
    } else if(chunk==head){
        head=chunk->_back;
        head->_front=nullptr;
        list_size--;
    } else if(chunk==tail){
        tail=chunk->_front;
        tail->_back=nullptr;
        list_size--;
    }
}

template <class PoolType>
MemPool<PoolType>::MemPool()
{
    this->_chunks_on_use = chunk_p_list();
    this->_num_chunks_on_use = 0;
    this->_majorPool = std::stack<chunk<PoolType>>();
    this->_subPool = std::vector<std::shared_ptr<PoolType>>();
    // 初始化监控线程
    initialize_monitor();
}

template <class PoolType>
MemPool<PoolType>::MemPool(std::size_t initial_size)
{
    this->_chunks_on_use = chunk_p_list();
    this->_num_chunks_on_use = 0;
    this->_subPool = std::vector<std::shared_ptr<PoolType>>();
    for (std::size_t i = 0; i < initial_size; i++)
        this->_majorPool.push(chunk<PoolType>());
    // 初始化监控线程
    initialize_monitor();
}

// MSVC的特殊写法
template <class PoolType>
template <class... ArrayParams, template <class...> class Array>
    requires std::ranges::input_range<Array<PoolType, ArrayParams...>>
MemPool<PoolType>::MemPool(Array<PoolType, ArrayParams...> &array)
{
    this->_chunks_on_use = chunk_p_list();
    this->_num_chunks_on_use = 0;
    this->_majorPool = std::stack<chunk<PoolType>>();
    this->_subPool = std::vector<std::shared_ptr<PoolType>>();
    this->_subPool.insert(this->_subPool.end(), array.begin(), array.end());
    // 初始化监控线程
    initialize_monitor();
}

// MSVC的特殊写法
template <class PoolType>
template <class... ArrayParams, template <class...> class Array>
    requires std::ranges::input_range<Array<PoolType, ArrayParams...>>
MemPool<PoolType>::MemPool(Array<PoolType, ArrayParams...> &array, std::size_t initial_size)
{
    this->_chunks_on_use = chunk_p_list(); 
    this->_num_chunks_on_use = 0;
    this->_majorPool = std::stack<chunk<PoolType>>();
    this->_subPool = std::vector<std::shared_ptr<PoolType>>();
    for (auto &&i : array)
        this->_subPool.push_back(std::move(i));
    array.clear();
    for (std::size_t i = 0; i < initial_size; i++)
        this->_majorPool.push(chunk<PoolType>());
    // 初始化监控线程
    initialize_monitor();
}

template <class PoolType>
std::vector<std::shared_ptr<PoolType>> MemPool<PoolType>::acquire(std::size_t obj_num)
{
    if (obj_num <= 0)
        return nullptr;

    // 计算申请量相对chunk大小的比例，向上取整得到所需块的数量
    // 计算分配了申请量之后，剩余的chunk数量，这个值可能是负的
    double ratio_chunk = static_cast<double>(obj_num) / static_cast<double>(chunk<PoolType>::_chunk_size);
    double ratio_chunk_num = static_cast<double>(ratio_chunk);
    std::size_t unused = this->_majorPool.size()-ratio_chunk_num-1;
    // 只要空间足够，那就分配，否则触发紧急扩容
    this->_num_chunks_on_use+=ratio_chunk_num+1;//计算所需的chunk数量，向上取整，再加1
    auto acquired_array = this->_majorPool.top().acquire_pArray();
    this->_chunks_on_use._append(std::move(this->_majorPool.pop()));
    if(unused>=0){
        // 还要操作链表内部的指针
        for(std::size_t i=0; i<ratio_chunk_num;i++){
            auto acquire_pArray_followed=this->_majorPool.top().acquire_pArray();
            acquired_array.insert(acquired_array.end(), std::move_iterator(acquire_pArray_followed.begin()), std::move_iterator(acquire_pArray_followed.end()));
            this->_chunks_on_use._append(std::move(this->_majorPool.pop()));
        }
        return std::move(acquired_array);
    }else{ 
        if(this->_majorPool.size()>0){
            // 紧急扩容
            need_emergency_expand = true;
            std::size_t current_chunk_num = this->_majorPool.size();
            for(std::size_t i=0;i<current_chunk_num;i++){
                auto acquired_array_followed = this->_majorPool.top().acquire_pArray();
                acquired_array.insert(acquired_array.end(), std::move_iterator(acquired_array_followed.begin()), std::move_iterator(acquired_array_followed.end()));
                this->_chunks_on_use._append(std::move(this->_majorPool.pop()));
            }
            for(std::size_t i=0;i<-unused;i++){
                auto new_chunk=chunk<PoolType>();
                auto new_chunk_array=new_chunk.acquire_pArray();
                acquired_array.insert(acquired_array.end(), std::move_iterator(new_chunk_array.begin()), std::move_iterator(new_chunk_array.end()));
                this->_chunks_on_use._append(std::move(new_chunk));
            }
            return std::move(acquired_array);
        }
    }
}

template <PoolType>
std::shared_ptr<PoolType> MemPool<PoolType>::acquire(){
    if(this->_subPool.size()>0)
        return this->_subPool.pop_back();
    else{
        this->_subPool.reserve(50);
        auto array = new PoolType[50];
        this->_subPool.push_back(this->_subPool.end(), std::begin(array), std::end(array));
        return this->_subPool.pop_back();
    }
}

template <class PoolType>
void MemPool<PoolType>::monitor()
{
    // 监控池子的状态，根据需要触发扩容操作
}

template <class PoolType>
void MemPool<PoolType>::initialize_monitor()
{
    // 初始化监控线程，分配内存给使用量数组和申请量数组
    this->_need_emergency_expand = false;
    this->_monitor_thread = std::thread(&MemPool<PoolType>::monitor, this);

    this->monitor_cycle_count=
}
