//              Copyright Catch2 Authors
// Distributed under the Boost Software License, Version 1.0.
//   (See accompanying file LICENSE.txt or copy at
//        https://www.boost.org/LICENSE_1_0.txt)

// SPDX-License-Identifier: BSL-1.0
#ifndef CATCH_DISTRIBUTED_TESTING_HPP_INCLUDED
#define CATCH_DISTRIBUTED_TESTING_HPP_INCLUDED

#include <catch2/catch_test_case_info.hpp>
#include <catch2/catch_totals.hpp>
#include <catch2/internal/catch_unique_ptr.hpp>
#include <catch2/internal/catch_optional.hpp>

#include <string>
#include <vector>
#include <map>
#include <chrono>
#include <memory>
#include <thread>
#include <mutex>
#include <condition_variable>

namespace Catch {

    /**
     * 分布式测试节点类型
     */
    enum class DistributedNodeType {
        Master,  // 主节点
        Slave    // 从节点
    };

    /**
     * 测试用例分配策略
     */
    enum class TestAssignmentStrategy {
        RoundRobin,  // 轮询分配
        LoadBalanced,  // 负载均衡分配
        Random  // 随机分配
    };

    /**
     * 分布式测试消息类型
     */
    enum class DistributedMessageType {
        TestCaseRequest,  // 请求测试用例
        TestCaseResponse,  // 响应测试用例
        TestResult,  // 测试结果
        TestComplete,  // 测试完成
        Shutdown  // 关闭节点
    };

    /**
     * 分布式测试消息
     */
    struct DistributedMessage {
        DistributedMessageType type;
        std::string content;
    };

    /**
     * 分布式测试通信接口
     * 用于节点之间的通信
     */
    class IDistributedCommunication {
    public:
        virtual ~IDistributedCommunication() = default;
        
        /**
         * 初始化通信
         * @param nodeType 节点类型
         * @param nodeId 节点ID
         * @param masterAddress 主节点地址
         * @return 初始化是否成功
         */
        virtual bool initialize(DistributedNodeType nodeType, int nodeId, const std::string& masterAddress = "") = 0;
        
        /**
         * 发送消息
         * @param message 消息
         * @param destinationNodeId 目标节点ID（-1表示广播）
         * @return 发送是否成功
         */
        virtual bool sendMessage(const DistributedMessage& message, int destinationNodeId = -1) = 0;
        
        /**
         * 接收消息
         * @param message 接收的消息
         * @param timeout 超时时间（毫秒，-1表示无限期等待）
         * @return 接收是否成功
         */
        virtual bool receiveMessage(DistributedMessage& message, int timeout = -1) = 0;
        
        /**
         * 关闭通信
         */
        virtual void shutdown() = 0;
        
        /**
         * 获取节点ID
         * @return 节点ID
         */
        virtual int getNodeId() const = 0;
        
        /**
         * 获取节点类型
         * @return 节点类型
         */
        virtual DistributedNodeType getNodeType() const = 0;
        
        /**
         * 获取节点数量
         * @return 节点数量
         */
        virtual int getNodeCount() const = 0;
    };

    /**
     * 分布式测试执行器接口
     * 用于执行分布式测试
     */
    class IDistributedTestExecutor {
    public:
        virtual ~IDistributedTestExecutor() = default;
        
        /**
         * 初始化执行器
         * @param communication 通信接口
         * @param assignmentStrategy 测试用例分配策略
         * @return 初始化是否成功
         */
        virtual bool initialize(Detail::unique_ptr<IDistributedCommunication>&& communication, TestAssignmentStrategy assignmentStrategy = TestAssignmentStrategy::RoundRobin) = 0;
        
        /**
         * 执行分布式测试
         * @param testCases 测试用例列表
         * @return 测试结果汇总
         */
        virtual Totals execute(const std::vector<TestCaseHandle>& testCases) = 0;
        
        /**
         * 关闭执行器
         */
        virtual void shutdown() = 0;
    };

    /**
     * 简单的分布式测试通信实现
     * 基于TCP/IP协议
     */
    class SimpleDistributedCommunication : public IDistributedCommunication {
    public:
        bool initialize(DistributedNodeType nodeType, int nodeId, const std::string& masterAddress = "") override;
        bool sendMessage(const DistributedMessage& message, int destinationNodeId = -1) override;
        bool receiveMessage(DistributedMessage& message, int timeout = -1) override;
        void shutdown() override;
        int getNodeId() const override;
        DistributedNodeType getNodeType() const override;
        int getNodeCount() const override;
    private:
        DistributedNodeType m_nodeType;
        int m_nodeId;
        int m_nodeCount;
        std::string m_masterAddress;
        int m_port;
        std::unique_ptr<class TcpServer> m_server;
        std::unique_ptr<class TcpClient> m_client;
        std::map<int, std::unique_ptr<class TcpClient>> m_clients;
        std::mutex m_mutex;
    };

    /**
     * 分布式测试执行器实现
     */
    class DistributedTestExecutor : public IDistributedTestExecutor {
    public:
        bool initialize(Detail::unique_ptr<IDistributedCommunication>&& communication, TestAssignmentStrategy assignmentStrategy = TestAssignmentStrategy::RoundRobin) override;
        Totals execute(const std::vector<TestCaseHandle>& testCases) override;
        void shutdown() override;
    private:
        // 主节点方法
        void masterExecute(const std::vector<TestCaseHandle>& testCases);
        void assignTestCases(const std::vector<TestCaseHandle>& testCases);
        void processSlaveMessage(const DistributedMessage& message, int slaveId);
        
        // 从节点方法
        void slaveExecute();
        void requestTestCase();
        void executeTestCase(const TestCaseHandle& testCase);
        void reportTestResult(const TestCaseResult& result);
        
        Detail::unique_ptr<IDistributedCommunication> m_communication;
        TestAssignmentStrategy m_assignmentStrategy;
        std::vector<TestCaseHandle> m_testCases;
        std::map<int, std::vector<TestCaseHandle>> m_assignedTestCases;
        std::map<int, Totals> m_slaveResults;
        std::mutex m_mutex;
        std::condition_variable m_condition;
        bool m_shutdownRequested;
    };

    /**
     * 分布式测试管理器
     * 用于管理分布式测试的执行
     */
    class DistributedTestManager {
    public:
        DistributedTestManager();
        ~DistributedTestManager();
        
        /**
         * 初始化分布式测试
         * @param nodeType 节点类型
         * @param nodeId 节点ID
         * @param masterAddress 主节点地址
         * @param assignmentStrategy 测试用例分配策略
         * @return 初始化是否成功
         */
        bool initialize(DistributedNodeType nodeType, int nodeId, const std::string& masterAddress = "", TestAssignmentStrategy assignmentStrategy = TestAssignmentStrategy::RoundRobin);
        
        /**
         * 执行分布式测试
         * @param testCases 测试用例列表
         * @return 测试结果汇总
         */
        Totals execute(const std::vector<TestCaseHandle>& testCases);
        
        /**
         * 关闭分布式测试
         */
        void shutdown();
        
        /**
         * 检查是否是分布式测试模式
         * @return 是否是分布式测试模式
         */
        bool isDistributedMode() const;
        
        /**
         * 获取节点ID
         * @return 节点ID
         */
        int getNodeId() const;
        
        /**
         * 获取节点类型
         * @return 节点类型
         */
        DistributedNodeType getNodeType() const;
        
        /**
         * 获取节点数量
         * @return 节点数量
         */
        int getNodeCount() const;
    private:
        Detail::unique_ptr<IDistributedTestExecutor> m_executor;
        bool m_initialized;
    };

    // 全局分布式测试管理器
    extern DistributedTestManager g_distributedTestManager;

} // namespace Catch

#endif // CATCH_DISTRIBUTED_TESTING_HPP_INCLUDED