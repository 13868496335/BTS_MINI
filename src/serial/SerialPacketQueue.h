#pragma once //防止头文件重复包含

#include "serial/SerialPacket.h"

#include <QMutex> //互斥锁
#include <QQueue> //队列

class SerialPacketQueue
{
public:
    //const SerialPacket &packet :实参只能是常量或者右值变量
    void enqueue(const SerialPacket &packet);//往队列里放数据
    bool tryDequeue(SerialPacket *packet);//尝试从队列取一个数据 ? 取到了 : 队列空
    bool isEmpty() const;//判断队列是否为空;const结尾：这个函数内不能修改成员变量的值,除非这个变量被mutable修饰，比如说互斥锁，解锁和上锁不影响业务逻辑，是同步控制的手段；多线程里极其常见

private:
    mutable QMutex m_mutex;//互斥锁,用于：多线程同步；const修饰的函数内可以修改该变量（进行上锁和解锁，不影响业务）
    QQueue<SerialPacket> m_packets;//真正存数据的队列
};
