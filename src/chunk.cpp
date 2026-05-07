#include "chunk.h"

template <typename T>
chunk<T>::chunk()
{
    this->_front = nullptr;
    this->_back = nullptr;
    this->_data_block = nullptr;
    if (!this->_data_block)
        this->_data_block = std::shared_ptr<T>(new T[chunk<T>::_chunk_size], [](T *p)
                                               { delete[] p; });
}

template <typename T>
std::vector<std::shared_ptr<T>> chunk<T>::acquire_pArray()
{
    if (!this->_data_block)
        this->_data_block = std::shared_ptr<T>(new T[chunk<T>::_chunk_size], [](T *p)
                                               { delete[] p; });
    std::vector<std::shared_ptr<T>> auth(chunk<T>::_chunk_size, nullptr);
    for (std::size_t i = 0; i < chunk<T>::_chunk_size; i++)
        auth.push_back(std::shared_ptr<T>(this->_data_block, (&this->_data_block).get()[i])); // 别名构造
    return std::move(auth);
}

template <typename T>
std::shared_ptr<T> chunk<T>::_get_FP()
{
    return this->_front;
}

template <typename T>
std::shared_ptr<T> chunk<T>::_get_BP()
{
    return this->_back;
}

template <typename T>
void chunk<T>::_set_FP(std::shared_ptr<T> ptr)
{
    this->_front = ptr;
}

template <typename T>
void chunk<T>::_set_BP(std::shared_ptr<T> ptr)
{
    this->_back = ptr;
}

template <typename T>
std::size_t chunk<T>::_get_chunk_reference_num()
{
    return this->_data_block.use_count();
}