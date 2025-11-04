//              Copyright Catch2 Authors
// Distributed under the Boost Software License, Version 1.0.
//   (See accompanying file LICENSE.txt or copy at
//        https://www.boost.org/LICENSE_1_0.txt)

// SPDX-License-Identifier: BSL-1.0
#ifndef CATCH_MACHINE_LEARNING_HPP_INCLUDED
#define CATCH_MACHINE_LEARNING_HPP_INCLUDED

#include <catch2/catch_test_case_info.hpp>
#include <catch2/catch_totals.hpp>
#include <catch2/internal/catch_unique_ptr.hpp>
#include <catch2/internal/catch_optional.hpp>

#include <string>
#include <vector>
#include <map>
#include <chrono>

namespace Catch {

    /**
     * 测试用例执行数据
     * 包含测试用例的元数据和执行结果
     */
    struct TestExecutionData {
        std::string testName;
        std::string className;
        std::string tags;
        SourceLineInfo lineInfo;
        bool passed;
        std::chrono::milliseconds executionTime;
        std::vector<std::string> affectedFiles;
    };

    /**
     * 机器学习模型接口
     * 用于预测测试用例发现缺陷的概率
     */
    class IMachineLearningModel {
    public:
        virtual ~IMachineLearningModel() = default;
        
        /**
         * 训练模型
         * @param trainingData 训练数据
         */
        virtual void train(const std::vector<TestExecutionData>& trainingData) = 0;
        
        /**
         * 预测测试用例发现缺陷的概率
         * @param testCaseInfo 测试用例信息
         * @return 预测概率（0-1之间）
         */
        virtual double predict(const TestCaseInfo& testCaseInfo) const = 0;
        
        /**
         * 保存模型到文件
         * @param filename 文件名
         */
        virtual void save(const std::string& filename) const = 0;
        
        /**
         * 从文件加载模型
         * @param filename 文件名
         */
        virtual void load(const std::string& filename) = 0;
    };

    /**
     * 简单的机器学习模型实现
     * 基于测试用例的历史失败率和执行时间进行预测
     */
    class SimpleMachineLearningModel : public IMachineLearningModel {
    public:
        void train(const std::vector<TestExecutionData>& trainingData) override;
        double predict(const TestCaseInfo& testCaseInfo) const override;
        void save(const std::string& filename) const override;
        void load(const std::string& filename) override;
    private:
        std::map<std::string, double> m_failureRates;
        std::map<std::string, std::chrono::milliseconds> m_averageExecutionTimes;
    };

    /**
     * 机器学习模型管理器
     * 用于管理机器学习模型的创建、训练和预测
     */
    class MachineLearningModelManager {
    public:
        MachineLearningModelManager();
        ~MachineLearningModelManager();
        
        /**
         * 设置模型
         * @param model 模型指针
         */
        void setModel(Detail::unique_ptr<IMachineLearningModel>&& model);
        
        /**
         * 训练模型
         * @param trainingData 训练数据
         */
        void train(const std::vector<TestExecutionData>& trainingData);
        
        /**
         * 预测测试用例发现缺陷的概率
         * @param testCaseInfo 测试用例信息
         * @return 预测概率（0-1之间）
         */
        double predict(const TestCaseInfo& testCaseInfo) const;
        
        /**
         * 保存模型到文件
         * @param filename 文件名
         */
        void save(const std::string& filename) const;
        
        /**
         * 从文件加载模型
         * @param filename 文件名
         */
        void load(const std::string& filename);
        
        /**
         * 获取默认模型
         * @return 默认模型指针
         */
        static Detail::unique_ptr<IMachineLearningModel> createDefaultModel();
    private:
        Detail::unique_ptr<IMachineLearningModel> m_model;
    };

    /**
     * 测试数据收集器
     * 用于收集测试用例的执行数据
     */
    class TestDataCollector {
    public:
        TestDataCollector();
        ~TestDataCollector();
        
        /**
         * 开始收集测试用例数据
         * @param testCaseInfo 测试用例信息
         */
        void startTestCase(const TestCaseInfo& testCaseInfo);
        
        /**
         * 结束收集测试用例数据
         * @param passed 测试用例是否通过
         */
        void endTestCase(bool passed);
        
        /**
         * 获取收集到的测试数据
         * @return 测试数据
         */
        std::vector<TestExecutionData> getTestData() const;
        
        /**
         * 保存测试数据到文件
         * @param filename 文件名
         */
        void saveTestData(const std::string& filename) const;
        
        /**
         * 从文件加载测试数据
         * @param filename 文件名
         */
        void loadTestData(const std::string& filename);
    private:
        std::vector<TestExecutionData> m_testData;
        Optional<TestExecutionData> m_currentTestData;
        std::chrono::high_resolution_clock::time_point m_testStartTime;
    };

} // namespace Catch

#endif // CATCH_MACHINE_LEARNING_HPP_INCLUDED