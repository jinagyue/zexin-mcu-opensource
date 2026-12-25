% =========================================================================
% 生成模糊 PID 调参波形
% 输出：
%   1. FuzzyPID_FourCase_Faceted.png     四工况分面转速响应
%   2. FuzzyPID_Response_Comparison.png  转速响应对比
%   2. FuzzyPID_Tuning_Waveforms.png     Kp/Ki/Kd 自适应调参波形
%   3. FuzzyPID_Disturbance_Zoom.png     扰动响应局部放大
%   4. FuzzyPID_Tuning_Delta_Zoom.png    扰动后参数变化局部放大
% =========================================================================
function Generate_FuzzyPID_Waveforms()
    clc;
    close all;

    docToolDir = fullfile(fileparts(mfilename('fullpath')), 'tmp', 'docs');
    if exist(fullfile(docToolDir, 'generate_module_comparison_assets.m'), 'file') == 2
        addpath(docToolDir);
        generate_module_comparison_assets();
        return;
    end

    modelName = 'FuzzyPID_AutoModel';
    targetSpeed = 1200;
    loadDisturbance = 300;
    loadTime = 1.2;
    stopTime = 4;

    baseKp = 2.2;
    baseKi = 0.04;
    baseKd = 0.16;

    fprintf('>> 正在生成/刷新 Simulink 模型...\n');
    FuzzyPID_Visualizer(false);
    load_system(modelName);

    set_param(modelName, 'StopTime', num2str(stopTime));
    set_param([modelName, '/Target'], 'After', num2str(targetSpeed));
    set_param([modelName, '/Target'], 'Time', '0');
    set_param([modelName, '/Load_Disturb'], 'Time', num2str(loadTime));
    set_param([modelName, '/Kp0'], 'Value', num2str(baseKp));
    set_param([modelName, '/Ki0'], 'Value', num2str(baseKi));
    set_param([modelName, '/Kd0'], 'Value', num2str(baseKd));

    fprintf('>> 正在运行传统 PID 无扰动基准仿真...\n');
    pidBaseData = runCase(modelName, false, 0);

    fprintf('>> 正在运行模糊 PID 无扰动基准仿真...\n');
    fuzzyBaseData = runCase(modelName, true, 0);

    fprintf('>> 正在运行传统 PID 负载扰动仿真...\n');
    pidData = runCase(modelName, false, loadDisturbance);

    fprintf('>> 正在运行模糊 PID 负载扰动调参仿真...\n');
    fuzzyData = runCase(modelName, true, loadDisturbance);

    makeFacetedFourCaseFigure(pidBaseData, fuzzyBaseData, pidData, fuzzyData, targetSpeed, loadTime);
    makeSingleCaseFigures(pidBaseData, fuzzyBaseData, pidData, fuzzyData, targetSpeed, loadTime);
    makeResponseFigure(pidData, fuzzyData, fuzzyBaseData, targetSpeed, loadTime);
    makeTuningFigure(fuzzyData, baseKp, baseKi, baseKd, loadTime);
    makeDisturbanceZoomFigure(pidData, fuzzyData, fuzzyBaseData, targetSpeed, loadTime);
    makeErrorResidualFigure(pidBaseData, fuzzyBaseData, pidData, fuzzyData, targetSpeed, loadTime);
    makeDeltaFigure(pidData, fuzzyData, targetSpeed, loadTime);
    makeTuningDeltaFigure(fuzzyData, baseKp, baseKi, baseKd, loadTime);
    reportMetrics(pidData, fuzzyData, targetSpeed, loadTime);

    save_system(modelName);
    fprintf('>> 波形生成完成：\n');
    fprintf('   %s\n', fullfile(pwd, 'FuzzyPID_FourCase_Faceted.png'));
    fprintf('   %s\n', fullfile(pwd, 'FuzzyPID_Case_Traditional_NoDisturb.png'));
    fprintf('   %s\n', fullfile(pwd, 'FuzzyPID_Case_Fuzzy_NoDisturb.png'));
    fprintf('   %s\n', fullfile(pwd, 'FuzzyPID_Case_Traditional_Disturb.png'));
    fprintf('   %s\n', fullfile(pwd, 'FuzzyPID_Case_Fuzzy_Disturb.png'));
    fprintf('   %s\n', fullfile(pwd, 'FuzzyPID_Response_Comparison.png'));
    fprintf('   %s\n', fullfile(pwd, 'FuzzyPID_Tuning_Waveforms.png'));
    fprintf('   %s\n', fullfile(pwd, 'FuzzyPID_Disturbance_Zoom.png'));
    fprintf('   %s\n', fullfile(pwd, 'FuzzyPID_Error_Residuals.png'));
    fprintf('   %s\n', fullfile(pwd, 'FuzzyPID_PID_Fuzzy_Delta.png'));
    fprintf('   %s\n', fullfile(pwd, 'FuzzyPID_Tuning_Delta_Zoom.png'));
end

function reportMetrics(pidData, fuzzyData, targetSpeed, loadTime)
    pidMetrics = calcMetrics(pidData, targetSpeed, loadTime);
    fuzzyMetrics = calcMetrics(fuzzyData, targetSpeed, loadTime);

    fid = fopen('FuzzyPID_Performance_Metrics.txt', 'w');
    cleanup = onCleanup(@() fclose(fid));
    fprintf(fid, '指标说明：IAE 为扰动后积分绝对误差，FinalError 为最终采样点误差，MeanFinalError 为末 0.5 s 平均稳态误差。\n');
    fprintf(fid, '控制方式,IAE,FinalError,MeanFinalError,MaxAbsErrorAfterDisturbance\n');
    fprintf(fid, '传统 PID,%.4f,%.4f,%.4f,%.4f\n', ...
        pidMetrics.iae, pidMetrics.finalError, pidMetrics.meanFinalError, pidMetrics.maxAbsError);
    fprintf(fid, '模糊 PID,%.4f,%.4f,%.4f,%.4f\n', ...
        fuzzyMetrics.iae, fuzzyMetrics.finalError, fuzzyMetrics.meanFinalError, fuzzyMetrics.maxAbsError);

    fprintf('>> 性能指标：\n');
    fprintf('   传统 PID: IAE=%.2f, 末段均值误差=%.2f r/min\n', ...
        pidMetrics.iae, pidMetrics.meanFinalError);
    fprintf('   模糊 PID: IAE=%.2f, 末段均值误差=%.2f r/min\n', ...
        fuzzyMetrics.iae, fuzzyMetrics.meanFinalError);
end

function metrics = calcMetrics(data, targetSpeed, loadTime)
    mask = data.time >= loadTime;
    err = targetSpeed - data.speed(mask);
    metrics.iae = trapz(data.time(mask), abs(err));
    metrics.finalError = targetSpeed - data.speed(end);
    finalMask = data.time >= max(data.time) - 0.5;
    metrics.meanFinalError = targetSpeed - mean(data.speed(finalMask));
    metrics.maxAbsError = max(abs(err));
end

function data = runCase(modelName, useFuzzy, loadDisturbance)
    fuzzyGain = num2str(double(useFuzzy));
    set_param([modelName, '/Switch_dKp'], 'Gain', fuzzyGain);
    set_param([modelName, '/Switch_dKi'], 'Gain', fuzzyGain);
    set_param([modelName, '/Switch_dKd'], 'Gain', fuzzyGain);
    set_param([modelName, '/Load_Disturb'], 'After', num2str(loadDisturbance));

    oldState = warning('query', 'all');
    cleanup = onCleanup(@() warning(oldState));
    warning('off', 'all');
    simOut = sim(modelName, 'ReturnWorkspaceOutputs', 'on');
    delete(cleanup);

    data.time = simOut.tout(:);
    data.speed = numericSignal(simOut.get('gui_speed'));
    data.params = numericSignal(simOut.get('gui_params'));
    data.speed = data.speed(:);

    if size(data.params, 2) ~= 3
        error('gui_params 应为三列数据：[Kp, Ki, Kd]。');
    end
end

function value = numericSignal(value)
    if isa(value, 'timeseries')
        value = value.Data;
    elseif isstruct(value) && isfield(value, 'signals')
        value = value.signals.values;
    end
end

function makeFacetedFourCaseFigure(pidBaseData, fuzzyBaseData, pidData, fuzzyData, targetSpeed, loadTime)
    fig = figure('Name', 'Fuzzy PID Four Case Facets', 'Color', 'w', ...
        'Position', [100, 80, 1180, 820]);
    tiledlayout(2, 2, 'TileSpacing', 'compact', 'Padding', 'compact');
    series = {
        pidBaseData, '传统 PID 无扰动', [0.30 0.30 0.30], '-', false;
        fuzzyBaseData, '模糊 PID 无扰动', [0.05 0.32 0.86], '--', false;
        pidData, '传统 PID + 负载扰动', [0.86 0.22 0.12], '-', true;
        fuzzyData, '模糊 PID + 负载扰动', [0.04 0.55 0.28], '-', true};
    yMax = max([pidBaseData.speed; fuzzyBaseData.speed; pidData.speed; fuzzyData.speed; targetSpeed]) * 1.08;
    for i = 1:4
        nexttile; hold on;
        data = series{i, 1};
        plot(data.time, smoothdata(data.speed, 'movmean', 9), series{i, 4}, ...
            'Color', series{i, 3}, 'LineWidth', 2.4);
        yline(targetSpeed, '--k', '目标转速', 'LineWidth', 1.1, 'LabelHorizontalAlignment', 'left');
        if series{i, 5}
            xline(loadTime, ':', '扰动', 'Color', [0.10 0.10 0.10], 'LineWidth', 1.2);
        end
        hold off; grid on;
        title(series{i, 2}, 'FontWeight', 'bold');
        xlabel('时间 / s'); ylabel('转速 / (r/min)');
        xlim([0, max(data.time)]); ylim([0, yMax]);
    end
    exportgraphics(fig, 'FuzzyPID_FourCase_Faceted.png', 'Resolution', 300);
    savefig(fig, 'FuzzyPID_FourCase_Faceted.fig');
end

function makeSingleCaseFigures(pidBaseData, fuzzyBaseData, pidData, fuzzyData, targetSpeed, loadTime)
    smoothWindow = 9;
    yAll = [pidBaseData.speed; fuzzyBaseData.speed; pidData.speed; fuzzyData.speed; targetSpeed];
    yGlobal = [0, max(yAll) * 1.08];
    singleCaseFigure(pidBaseData, targetSpeed, loadTime, false, '传统 PID 无扰动', ...
        [0.25 0.25 0.25], '-', yGlobal, smoothWindow, 'FuzzyPID_Case_Traditional_NoDisturb.png');
    singleCaseFigure(fuzzyBaseData, targetSpeed, loadTime, false, '模糊 PID 无扰动', ...
        [0.05 0.32 0.86], '--', yGlobal, smoothWindow, 'FuzzyPID_Case_Fuzzy_NoDisturb.png');
    singleCaseFigure(pidData, targetSpeed, loadTime, true, '传统 PID + 负载扰动', ...
        [0.86 0.22 0.12], '-', yGlobal, smoothWindow, 'FuzzyPID_Case_Traditional_Disturb.png');
    singleCaseFigure(fuzzyData, targetSpeed, loadTime, true, '模糊 PID + 负载扰动', ...
        [0.04 0.55 0.28], '-', yGlobal, smoothWindow, 'FuzzyPID_Case_Fuzzy_Disturb.png');
end

function singleCaseFigure(data, targetSpeed, loadTime, hasDisturbance, titleText, color, lineStyle, yGlobal, smoothWindow, outFile)
    speed = smoothdata(data.speed, 'movmean', smoothWindow);
    err = targetSpeed - speed;
    fig = figure('Name', titleText, 'Color', 'w', 'Position', [120, 80, 1040, 720]);
    tiledlayout(2, 1, 'TileSpacing', 'compact', 'Padding', 'compact');

    nexttile; hold on;
    plot(data.time, speed, lineStyle, 'Color', color, 'LineWidth', 2.6);
    yline(targetSpeed, '--k', '目标转速', 'LineWidth', 1.2, 'LabelHorizontalAlignment', 'left');
    if hasDisturbance
        xline(loadTime, ':k', '负载扰动', 'LineWidth', 1.2);
    end
    hold off; grid on;
    title([titleText, '：全局转速响应']);
    xlabel('时间 / s'); ylabel('转速 / (r/min)');
    xlim([0, max(data.time)]); ylim(yGlobal);

    nexttile; hold on;
    plot(data.time, err, lineStyle, 'Color', color, 'LineWidth', 2.6);
    yline(0, '--k', '零误差', 'LineWidth', 1.1);
    if hasDisturbance
        xline(loadTime, ':k', '负载扰动', 'LineWidth', 1.2);
        tMin = loadTime - 0.15;
        metricText = sprintf('末段均值误差 %.2f r/min，最终误差 %.2f r/min', ...
            targetSpeed - mean(data.speed(data.time >= max(data.time)-0.5)), targetSpeed - data.speed(end));
        yText = max(err(data.time >= tMin));
        text(tMin + 0.04, yText * 0.82, metricText, 'FontName', 'Microsoft YaHei', ...
            'FontSize', 11, 'BackgroundColor', 'white', 'EdgeColor', [0.7 0.7 0.7]);
        xlim([tMin, max(data.time)]);
        tightYLim([err(data.time >= tMin); 0]);
        title([titleText, '：扰动后误差局部放大']);
    else
        tMin = 0.7;
        xlim([tMin, max(data.time)]);
        tightYLim([err(data.time >= tMin); 0]);
        title([titleText, '：稳态误差局部放大']);
    end
    hold off; grid on;
    xlabel('时间 / s'); ylabel('误差 / (r/min)');

    exportgraphics(fig, outFile, 'Resolution', 300);
    savefig(fig, strrep(outFile, '.png', '.fig'));
end

function makeResponseFigure(pidData, fuzzyData, fuzzyBaseData, targetSpeed, loadTime)
    fig = figure('Name', 'Fuzzy PID Response Comparison', 'Color', 'w', ...
        'Position', [120, 120, 980, 520]);
    smoothWindow = 9;
    fuzzyBaseSpeed = smoothdata(fuzzyBaseData.speed, 'movmean', smoothWindow);
    pidSpeed = smoothdata(pidData.speed, 'movmean', smoothWindow);
    fuzzySpeed = smoothdata(fuzzyData.speed, 'movmean', smoothWindow);

    plot(fuzzyBaseData.time, fuzzyBaseSpeed, '-', 'Color', [0.70 0.70 0.70], 'LineWidth', 1.3);
    hold on;
    plot(pidData.time, pidSpeed, '-', 'Color', [0.25 0.25 0.25], 'LineWidth', 1.8);
    plot(fuzzyData.time, fuzzySpeed, '-', 'Color', [0.05 0.35 0.85], 'LineWidth', 2.2);
    yline(targetSpeed, '--', 'Color', [0.8 0.1 0.1], 'LineWidth', 1.5);
    xline(loadTime, ':', 'Color', [0.1 0.55 0.25], 'LineWidth', 1.3);
    hold off;

    grid on;
    xlabel('时间 / s');
    ylabel('转速 / (r/min)');
    title('同一负载扰动下传统 PID 与模糊 PID 转速响应对比');
    legend({'模糊 PID 无扰动趋势', '传统 PID + 扰动趋势', '模糊 PID + 扰动趋势', '目标转速', '负载扰动'}, ...
        'Location', 'southeast');
    xlim([0, max(fuzzyData.time)]);
    ylim([0, max(targetSpeed * 1.25, max(fuzzySpeed) * 1.1)]);

    exportgraphics(fig, 'FuzzyPID_Response_Comparison.png', 'Resolution', 300);
    savefig(fig, 'FuzzyPID_Response_Comparison.fig');
end

function makeDisturbanceZoomFigure(pidData, fuzzyData, fuzzyBaseData, targetSpeed, loadTime)
    tMin = loadTime - 0.25;
    tMax = loadTime + 2.2;
    fig = figure('Name', 'Fuzzy PID Disturbance Zoom', 'Color', 'w', ...
        'Position', [150, 60, 980, 900]);
    tiledlayout(3, 1, 'TileSpacing', 'compact', 'Padding', 'compact');

    smoothWindow = 9;
    fuzzyBaseSpeed = smoothdata(fuzzyBaseData.speed, 'movmean', smoothWindow);
    pidSpeed = smoothdata(pidData.speed, 'movmean', smoothWindow);
    fuzzySpeed = smoothdata(fuzzyData.speed, 'movmean', smoothWindow);

    nexttile;
    plot(fuzzyBaseData.time, fuzzyBaseSpeed, '-', 'Color', [0.70 0.70 0.70], 'LineWidth', 1.4);
    hold on;
    plot(pidData.time, pidSpeed, '-', 'Color', [0.25 0.25 0.25], 'LineWidth', 1.9);
    plot(fuzzyData.time, fuzzySpeed, '-', 'Color', [0.05 0.35 0.85], 'LineWidth', 2.3);
    yline(targetSpeed, '--', 'Color', [0.8 0.1 0.1], 'LineWidth', 1.4);
    xline(loadTime, ':', 'Color', [0.1 0.55 0.25], 'LineWidth', 1.4);
    hold off;

    grid on;
    xlabel('时间 / s');
    ylabel('转速 / (r/min)');
    title('负载扰动响应局部放大');
    legend({'模糊 PID 无扰动趋势', '传统 PID + 扰动趋势', '模糊 PID + 扰动趋势', '目标转速', '负载扰动'}, ...
        'Location', 'southeast');
    xlim([tMin, tMax]);

    zoomMask = fuzzyData.time >= tMin & fuzzyData.time <= tMax;
    zoomValues = [pidSpeed(zoomMask); fuzzySpeed(zoomMask); fuzzyBaseSpeed(zoomMask); targetSpeed];
    yPad = 0.18 * max(1, max(zoomValues) - min(zoomValues));
    ylim([min(zoomValues) - yPad, max(zoomValues) + yPad]);

    nexttile;
    pidErr = targetSpeed - pidSpeed;
    fuzzyErr = targetSpeed - fuzzySpeed;
    plot(pidData.time, pidErr, '-', 'Color', [0.25 0.25 0.25], 'LineWidth', 1.9);
    hold on;
    plot(fuzzyData.time, fuzzyErr, '-', 'Color', [0.05 0.35 0.85], 'LineWidth', 2.3);
    yline(0, '--', 'Color', [0.8 0.1 0.1], 'LineWidth', 1.2);
    xline(loadTime, ':', 'Color', [0.1 0.55 0.25], 'LineWidth', 1.2);
    hold off;

    finalMask = fuzzyData.time >= max(fuzzyData.time) - 0.5;
    pidMeanErr = targetSpeed - mean(pidData.speed(finalMask));
    fuzzyMeanErr = targetSpeed - mean(fuzzyData.speed(finalMask));
    grid on;
    xlabel('时间 / s');
    ylabel('误差 / (r/min)');
    title(sprintf('扰动后稳态误差对比：传统 PID %.2f r/min，模糊 PID %.2f r/min', ...
        pidMeanErr, fuzzyMeanErr));
    legend({'传统 PID 误差', '模糊 PID 误差', '零误差', '负载扰动'}, 'Location', 'northeast');
    xlim([tMin, tMax]);
    errMask = fuzzyData.time >= tMin & fuzzyData.time <= tMax;
    errValues = [pidErr(errMask); fuzzyErr(errMask); 0];
    errPad = 0.15 * max(1, max(errValues) - min(errValues));
    ylim([min(errValues) - errPad, max(errValues) + errPad]);

    nexttile;
    steadyMin = loadTime + 0.3;
    plot(pidData.time, pidErr, '-', 'Color', [0.25 0.25 0.25], 'LineWidth', 2.0);
    hold on;
    plot(fuzzyData.time, fuzzyErr, '-', 'Color', [0.05 0.35 0.85], 'LineWidth', 2.4);
    yline(0, '--', 'Color', [0.8 0.1 0.1], 'LineWidth', 1.2);
    hold off;

    steadyMask = fuzzyData.time >= steadyMin & fuzzyData.time <= tMax;
    steadyValues = [pidErr(steadyMask); fuzzyErr(steadyMask); 0];
    steadyPad = 0.20 * max(1, max(steadyValues) - min(steadyValues));
    grid on;
    xlabel('时间 / s');
    ylabel('误差 / (r/min)');
    title('扰动恢复后残余误差放大');
    legend({'传统 PID 误差', '模糊 PID 误差', '零误差'}, 'Location', 'northeast');
    xlim([steadyMin, tMax]);
    ylim([min(steadyValues) - steadyPad, max(steadyValues) + steadyPad]);

    exportgraphics(fig, 'FuzzyPID_Disturbance_Zoom.png', 'Resolution', 300);
    savefig(fig, 'FuzzyPID_Disturbance_Zoom.fig');
end

function makeErrorResidualFigure(pidBaseData, fuzzyBaseData, pidData, fuzzyData, targetSpeed, loadTime)
    fig = figure('Name', 'Fuzzy PID Error Residuals', 'Color', 'w', ...
        'Position', [110, 80, 1080, 720]);
    tiledlayout(2, 1, 'TileSpacing', 'compact', 'Padding', 'compact');
    smoothWindow = 9;
    tMin = loadTime + 0.45;
    tMax = max(fuzzyData.time);

    nexttile; hold on;
    plotError(pidBaseData, targetSpeed, [0.45 0.45 0.45], '-', 1.8, smoothWindow);
    plotError(fuzzyBaseData, targetSpeed, [0.05 0.32 0.86], '--', 2.2, smoothWindow);
    plotError(pidData, targetSpeed, [0.86 0.22 0.12], '-', 2.2, smoothWindow);
    plotError(fuzzyData, targetSpeed, [0.04 0.55 0.28], '-', 2.6, smoothWindow);
    yline(0, '--k', 'LineWidth', 1.0);
    xline(loadTime, ':k', 'LineWidth', 1.1);
    hold off; grid on;
    title('四工况误差残余对比');
    xlabel('时间 / s'); ylabel('目标 - 实际 / (r/min)');
    legend({'传统 PID 无扰动', '模糊 PID 无扰动', '传统 PID + 扰动', '模糊 PID + 扰动', '零误差', '扰动时刻'}, 'Location', 'northeast');
    xlim([0, tMax]);

    nexttile; hold on;
    plotError(pidBaseData, targetSpeed, [0.45 0.45 0.45], '-', 1.8, smoothWindow);
    plotError(fuzzyBaseData, targetSpeed, [0.05 0.32 0.86], '--', 2.2, smoothWindow);
    plotError(pidData, targetSpeed, [0.86 0.22 0.12], '-', 2.2, smoothWindow);
    plotError(fuzzyData, targetSpeed, [0.04 0.55 0.28], '-', 2.6, smoothWindow);
    yline(0, '--k', 'LineWidth', 1.0);
    hold off; grid on;
    title('恢复后误差残余局部放大');
    xlabel('时间 / s'); ylabel('目标 - 实际 / (r/min)');
    xlim([tMin, tMax]);
    errs = errorWindowValues({pidBaseData, fuzzyBaseData, pidData, fuzzyData}, targetSpeed, tMin, tMax, smoothWindow);
    tightYLim([errs; 0]);
    exportgraphics(fig, 'FuzzyPID_Error_Residuals.png', 'Resolution', 300);
    savefig(fig, 'FuzzyPID_Error_Residuals.fig');
end

function makeDeltaFigure(pidData, fuzzyData, targetSpeed, loadTime)
    fig = figure('Name', 'Fuzzy PID minus Traditional PID', 'Color', 'w', ...
        'Position', [130, 90, 1040, 660]);
    tiledlayout(2, 1, 'TileSpacing', 'compact', 'Padding', 'compact');
    smoothWindow = 9;
    t = fuzzyData.time;
    pidSpeed = interp1(pidData.time, smoothdata(pidData.speed, 'movmean', smoothWindow), t, 'linear', 'extrap');
    fuzzySpeed = smoothdata(fuzzyData.speed, 'movmean', smoothWindow);
    speedDelta = fuzzySpeed - pidSpeed;
    errDelta = (targetSpeed - fuzzySpeed) - (targetSpeed - pidSpeed);
    mask = t >= loadTime - 0.15;

    nexttile; hold on;
    plot(t, speedDelta, '-', 'Color', [0.05 0.32 0.86], 'LineWidth', 2.4);
    yline(0, '--k', 'LineWidth', 1.0);
    xline(loadTime, ':k', 'LineWidth', 1.2);
    hold off; grid on;
    title('扰动工况转速差值放大：模糊 PID - 传统 PID');
    xlabel('时间 / s'); ylabel('转速差 / (r/min)');
    xlim([loadTime - 0.15, max(t)]);
    tightYLim([speedDelta(mask); 0]);

    nexttile; hold on;
    plot(t, errDelta, '-', 'Color', [0.86 0.22 0.12], 'LineWidth', 2.4);
    yline(0, '--k', 'LineWidth', 1.0);
    xline(loadTime, ':k', 'LineWidth', 1.2);
    hold off; grid on;
    title('扰动工况误差差值放大：模糊 PID 误差 - 传统 PID 误差');
    xlabel('时间 / s'); ylabel('误差差 / (r/min)');
    xlim([loadTime - 0.15, max(t)]);
    tightYLim([errDelta(mask); 0]);
    exportgraphics(fig, 'FuzzyPID_PID_Fuzzy_Delta.png', 'Resolution', 300);
    savefig(fig, 'FuzzyPID_PID_Fuzzy_Delta.fig');
end

function plotError(data, targetSpeed, color, lineStyle, lineWidth, smoothWindow)
    err = targetSpeed - smoothdata(data.speed, 'movmean', smoothWindow);
    plot(data.time, err, lineStyle, 'Color', color, 'LineWidth', lineWidth);
end

function values = errorWindowValues(dataList, targetSpeed, tMin, tMax, smoothWindow)
    values = [];
    for i = 1:numel(dataList)
        data = dataList{i};
        err = targetSpeed - smoothdata(data.speed, 'movmean', smoothWindow);
        mask = data.time >= tMin & data.time <= tMax;
        values = [values; err(mask)]; %#ok<AGROW>
    end
end

function tightYLim(values)
    yMin = min(values);
    yMax = max(values);
    if abs(yMax - yMin) < eps
        yMin = yMin - 1;
        yMax = yMax + 1;
    else
        pad = 0.16 * (yMax - yMin);
        yMin = yMin - pad;
        yMax = yMax + pad;
    end
    ylim([yMin, yMax]);
end

function makeTuningDeltaFigure(fuzzyData, baseKp, baseKi, baseKd, loadTime)
    fig = figure('Name', 'Fuzzy PID Tuning Delta Zoom', 'Color', 'w', ...
        'Position', [160, 80, 980, 720]);
    tiledlayout(3, 1, 'TileSpacing', 'compact', 'Padding', 'compact');

    tMin = loadTime - 0.25;
    tMax = loadTime + 2.2;
    smoothWindow = 5;

    drawDeltaTile(fuzzyData.time, smoothdata(fuzzyData.params(:, 1) - baseKp, 'movmean', smoothWindow), ...
        loadTime, tMin, tMax, '\DeltaKp 扰动后变化', '\DeltaKp');
    drawDeltaTile(fuzzyData.time, smoothdata(fuzzyData.params(:, 2) - baseKi, 'movmean', smoothWindow), ...
        loadTime, tMin, tMax, '\DeltaKi 扰动后变化', '\DeltaKi');
    drawDeltaTile(fuzzyData.time, smoothdata(fuzzyData.params(:, 3) - baseKd, 'movmean', smoothWindow), ...
        loadTime, tMin, tMax, '\DeltaKd 扰动后变化', '\DeltaKd');

    exportgraphics(fig, 'FuzzyPID_Tuning_Delta_Zoom.png', 'Resolution', 300);
    savefig(fig, 'FuzzyPID_Tuning_Delta_Zoom.fig');
end

function drawDeltaTile(time, value, loadTime, tMin, tMax, titleText, yText)
    nexttile;
    plot(time, value, '-', 'Color', [0.05 0.35 0.85], 'LineWidth', 2.0);
    hold on;
    yline(0, '--', 'Color', [0.75 0.2 0.2], 'LineWidth', 1.2);
    xline(loadTime, ':', 'Color', [0.1 0.55 0.25], 'LineWidth', 1.1);
    hold off;

    grid on;
    xlabel('时间 / s');
    ylabel(yText);
    title(titleText);
    legend({yText, '基准值', '负载扰动'}, 'Location', 'best');
    xlim([tMin, tMax]);

    mask = time >= tMin & time <= tMax;
    yMin = min(value(mask));
    yMax = max(value(mask));
    if abs(yMax - yMin) < eps
        yMin = yMin - 0.1;
        yMax = yMax + 0.1;
    else
        pad = 0.12 * (yMax - yMin);
        yMin = yMin - pad;
        yMax = yMax + pad;
    end
    ylim([yMin, yMax]);
end

function makeTuningFigure(fuzzyData, baseKp, baseKi, baseKd, loadTime)
    fig = figure('Name', 'Fuzzy PID Tuning Waveforms', 'Color', 'w', ...
        'Position', [140, 80, 980, 720]);
    tiledlayout(3, 1, 'TileSpacing', 'compact', 'Padding', 'compact');

    drawParamTile(fuzzyData.time, fuzzyData.params(:, 1), baseKp, loadTime, ...
        'Kp 自适应调节波形', 'Kp');
    drawParamTile(fuzzyData.time, fuzzyData.params(:, 2), baseKi, loadTime, ...
        'Ki 自适应调节波形', 'Ki');
    drawParamTile(fuzzyData.time, fuzzyData.params(:, 3), baseKd, loadTime, ...
        'Kd 自适应调节波形', 'Kd');

    exportgraphics(fig, 'FuzzyPID_Tuning_Waveforms.png', 'Resolution', 300);
    savefig(fig, 'FuzzyPID_Tuning_Waveforms.fig');
end

function drawParamTile(time, value, baseValue, loadTime, titleText, yText)
    nexttile;
    plot(time, value, '-', 'Color', [0.05 0.35 0.85], 'LineWidth', 2.0);
    hold on;
    yline(baseValue, '--', 'Color', [0.75 0.2 0.2], 'LineWidth', 1.2);
    xline(loadTime, ':', 'Color', [0.1 0.55 0.25], 'LineWidth', 1.1);
    hold off;

    grid on;
    xlabel('时间 / s');
    ylabel(yText);
    title(titleText);
    legend({yText, '初始值', '负载扰动'}, 'Location', 'best');
    xlim([0, max(time)]);

    yMin = min(value);
    yMax = max(value);
    if abs(yMax - yMin) < eps
        yMin = yMin - 0.1 * max(1, abs(yMin));
        yMax = yMax + 0.1 * max(1, abs(yMax));
    else
        pad = 0.12 * (yMax - yMin);
        yMin = yMin - pad;
        yMax = yMax + pad;
    end
    ylim([yMin, yMax]);
end
