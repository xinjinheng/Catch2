//              Copyright Catch2 Authors
// Distributed under the Boost Software License, Version 1.0.
//   (See accompanying file LICENSE.txt or copy at
//        https://www.boost.org/LICENSE_1_0.txt)

// SPDX-License-Identifier: BSL-1.0
#include <catch2/internal/catch_machine_learning.hpp>
#include <catch2/internal/catch_file.hpp>
#include <catch2/internal/catch_json.hpp>
#include <catch2/internal/catch_console_colour.hpp>

#include <fstream>
#include <sstream>
#include <algorithm>
#include <numeric>

namespace Catch {

    ///////////////////////////////////////////////////////////////////////////
    // TestDataCollector implementation
    ///////////////////////////////////////////////////////////////////////////
    
    TestDataCollector::TestDataCollector() :
        m_currentTestData(Detail::none) {
    }
    
    TestDataCollector::~TestDataCollector() {
    }
    
    void TestDataCollector::startTestCase(const TestCaseInfo& testCaseInfo) {
        m_currentTestData = TestExecutionData {
            testCaseInfo.name,
            testCaseInfo.className,
            testCaseInfo.tagsAsString(),
            testCaseInfo.lineInfo,
            false,
            std::chrono::milliseconds(0),
            {}
        };
        m_testStartTime = std::chrono::high_resolution_clock::now();
    }
    
    void TestDataCollector::endTestCase(bool passed) {
        if (m_currentTestData) {
            auto endTime = std::chrono::high_resolution_clock::now();
            auto executionTime = std::chrono::duration_cast<std::chrono::milliseconds>(endTime - m_testStartTime);
            
            m_currentTestData->passed = passed;
            m_currentTestData->executionTime = executionTime;
            
            m_testData.push_back(*m_currentTestData);
            m_currentTestData = Detail::none;
        }
    }
    
    std::vector<TestExecutionData> TestDataCollector::getTestData() const {
        return m_testData;
    }
    
    void TestDataCollector::saveTestData(const std::string& filename) const {
        Json::Value root;
        
        for (const auto& testData : m_testData) {
            Json::Value test;
            test["testName"] = testData.testName;
            test["className"] = testData.className;
            test["tags"] = testData.tags;
            test["lineInfo"] = testData.lineInfo.toString();
            test["passed"] = testData.passed;
            test["executionTime"] = testData.executionTime.count();
            
            Json::Value affectedFiles;
            for (const auto& file : testData.affectedFiles) {
                affectedFiles.append(file);
            }
            test["affectedFiles"] = affectedFiles;
            
            root.append(test);
        }
        
        std::ofstream file(filename);
        if (file.is_open()) {
            file << root;
            file.close();
        }
    }
    
    void TestDataCollector::loadTestData(const std::string& filename) {
        std::ifstream file(filename);
        if (file.is_open()) {
            Json::Value root;
            file >> root;
            
            m_testData.clear();
            for (const auto& test : root) {
                TestExecutionData testData;
                testData.testName = test["testName"].asString();
                testData.className = test["className"].asString();
                testData.tags = test["tags"].asString();
                testData.lineInfo = SourceLineInfo(test["lineInfo"].asString());
                testData.passed = test["passed"].asBool();
                testData.executionTime = std::chrono::milliseconds(test["executionTime"].asInt());
                
                for (const auto& file : test["affectedFiles"]) {
                    testData.affectedFiles.push_back(file.asString());
                }
                
                m_testData.push_back(testData);
            }
            
            file.close();
        }
    }
    
    ///////////////////////////////////////////////////////////////////////////
    // SimpleMachineLearningModel implementation
    ///////////////////////////////////////////////////////////////////////////
    
    void SimpleMachineLearningModel::train(const std::vector<TestExecutionData>& trainingData) {
        m_failureRates.clear();
        m_averageExecutionTimes.clear();
        
        // 计算每个测试用例的失败率
        std::map<std::string, int> testCounts;
        std::map<std::string, int> failureCounts;
        std::map<std::string, std::vector<std::chrono::milliseconds>> executionTimes;
        
        for (const auto& testData : trainingData) {
            std::string testId = testData.testName + ":" + testData.className;
            
            testCounts[testId]++;
            if (!testData.passed) {
                failureCounts[testId]++;
            }
            executionTimes[testId].push_back(testData.executionTime);
        }
        
        for (const auto& [testId, count] : testCounts) {
            double failureRate = static_cast<double>(failureCounts[testId]) / count;
            m_failureRates[testId] = failureRate;
            
            auto& times = executionTimes[testId];
            auto averageTime = std::accumulate(times.begin(), times.end(), std::chrono::milliseconds(0)) / times.size();
            m_averageExecutionTimes[testId] = averageTime;
        }
    }
    
    double SimpleMachineLearningModel::predict(const TestCaseInfo& testCaseInfo) const {
        std::string testId = testCaseInfo.name + ":" + testCaseInfo.className;
        
        // 默认失败率为0.5
        double failureRate = 0.5;
        if (m_failureRates.find(testId) != m_failureRates.end()) {
            failureRate = m_failureRates.at(testId);
        }
        
        // 默认执行时间为100ms
        std::chrono::milliseconds averageExecutionTime(100);
        if (m_averageExecutionTimes.find(testId) != m_averageExecutionTimes.end()) {
            averageExecutionTime = m_averageExecutionTimes.at(testId);
        }
        
        // 失败率越高，优先级越高
        // 执行时间越短，优先级越高
        double priority = failureRate * (1.0 / (averageExecutionTime.count() + 1));
        
        // 确保优先级在0-1之间
        return std::max(0.0, std::min(1.0, priority));
    }
    
    void SimpleMachineLearningModel::save(const std::string& filename) const {
        Json::Value root;
        
        Json::Value failureRates;
        for (const auto& [testId, rate] : m_failureRates) {
            failureRates[testId] = rate;
        }
        root["failureRates"] = failureRates;
        
        Json::Value averageExecutionTimes;
        for (const auto& [testId, time] : m_averageExecutionTimes) {
            averageExecutionTimes[testId] = time.count();
        }
        root["averageExecutionTimes"] = averageExecutionTimes;
        
        std::ofstream file(filename);
        if (file.is_open()) {
            file << root;
            file.close();
        }
    }
    
    void SimpleMachineLearningModel::load(const std::string& filename) {
        std::ifstream file(filename);
        if (file.is_open()) {
            Json::Value root;
            file >> root;
            
            m_failureRates.clear();
            for (const auto& testId : root["failureRates"].getMemberNames()) {
                m_failureRates[testId] = root["failureRates"][testId].asDouble();
            }
            
            m_averageExecutionTimes.clear();
            for (const auto& testId : root["averageExecutionTimes"].getMemberNames()) {
                m_averageExecutionTimes[testId] = std::chrono::milliseconds(root["averageExecutionTimes"][testId].asInt());
            }
            
            file.close();
        }
    }
    
    ///////////////////////////////////////////////////////////////////////////
    // MachineLearningModelManager implementation
    ///////////////////////////////////////////////////////////////////////////
    
    MachineLearningModelManager::MachineLearningModelManager() :
        m_model(createDefaultModel()) {
    }
    
    MachineLearningModelManager::~MachineLearningModelManager() {
    }
    
    void MachineLearningModelManager::setModel(Detail::unique_ptr<IMachineLearningModel>&& model) {
        m_model = std::move(model);
    }
    
    void MachineLearningModelManager::train(const std::vector<TestExecutionData>& trainingData) {
        if (m_model) {
            m_model->train(trainingData);
        }
    }
    
    double MachineLearningModelManager::predict(const TestCaseInfo& testCaseInfo) const {
        if (m_model) {
            return m_model->predict(testCaseInfo);
        }
        return 0.5; // 默认值
    }
    
    void MachineLearningModelManager::save(const std::string& filename) const {
        if (m_model) {
            m_model->save(filename);
        }
    }
    
    void MachineLearningModelManager::load(const std::string& filename) {
        if (m_model) {
            m_model->load(filename);
        }
    }
    
    Detail::unique_ptr<IMachineLearningModel> MachineLearningModelManager::createDefaultModel() {
        return Detail::make_unique<SimpleMachineLearningModel>();
    }
    
} // namespace Catch