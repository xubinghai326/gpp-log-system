-- Top 10 错误码
SELECT ErrorCode, Frequency
FROM ErrorSummary
ORDER BY Frequency DESC
LIMIT 10;

-- 按模块统计错误量与平均延迟
SELECT Module,
       COUNT(*) AS ErrorCount,
       ROUND(AVG(LatencyMs), 2) AS AvgLatencyMs
FROM ErrorEvents
GROUP BY Module
ORDER BY ErrorCount DESC;

-- 查询某个游戏在高延迟异常中的分布
SELECT GameId,
       ErrorCode,
       COUNT(*) AS ErrorCount
FROM ErrorEvents
WHERE LatencyMs >= 1500
GROUP BY GameId, ErrorCode
ORDER BY ErrorCount DESC;

-- 查询指定错误码的时间轨迹
SELECT LogTime, GameId, Module, ErrorCode, LatencyMs
FROM ErrorEvents
WHERE ErrorCode = 'ERR_TIMEOUT'
ORDER BY LogTime
LIMIT 100;

-- 查询某个模块在异常期间最慢的 20 条事件
SELECT LogTime, GameId, Module, ErrorCode, LatencyMs
FROM ErrorEvents
WHERE Module = 'PAYMENT'
ORDER BY LatencyMs DESC, LogTime ASC
LIMIT 20;
