% =========================================================================
% 毕业设计：模糊 PID 电机调速对比可视化仿真平台 (涅槃极速版)
% 包含：1. 模糊PID控制器生成 | 2. Simulink模型搭建 | 3. 可视化GUI界面
% 核心特性：
% - 警告绝对隔离与界面防手抖互斥锁 (防界面假死)
% - 强制刷新模型缓存 (防后台残留)
% - 匹配1500转的跑车级电机本体物理模型 (防限幅卡死在36转)
% - 5ms 固定步长解算器，完美模拟真实 MCU 离散运行环境 (防微分突变卡死)
% =========================================================================
function FuzzyPID_Visualizer(openGui)
    if nargin < 1
        openGui = true;
    end

    clc;
    
    % 第一步：检查并初始化系统
    modelName = 'FuzzyPID_AutoModel';
    disp('>> 正在初始化模糊 PID 仿真环境...');
    
    % 生成模糊控制器变量写入工作区
    createFuzzyPID_FIS();
    
    % 强制关闭后台残留的老模型，确保每次都使用最新参数重新搭建
    if bdIsLoaded(modelName)
        close_system(modelName, 0); 
    end
    buildSimulinkModel(modelName);
    
    if openGui
        % 第二步：启动交互式 GUI 界面
        launchGUI(modelName);
    else
        save_system(modelName);
        disp('>> 已完成 Simulink 模型生成与保存。');
    end
end

%% ========================================================================
%  模块 1：设计模糊 PID 控制器 (2输入，3输出)
% =========================================================================
function createFuzzyPID_FIS()
    fis = mamfis('Name', 'FuzzyPID');
    
    % 输入
    fis = addInput(fis, [-3 3], 'Name', 'E');
    mf_names = {'NB', 'NM', 'ZO', 'PM', 'PB'};
    params_in = {[-4 -3 -1.5], [-3 -1.5 0], [-1.5 0 1.5], [0 1.5 3], [1.5 3 4]};
    for i=1:5, fis = addMF(fis, 'E', 'trimf', params_in{i}, 'Name', mf_names{i}); end
    
    fis = addInput(fis, [-3 3], 'Name', 'EC');
    for i=1:5, fis = addMF(fis, 'EC', 'trimf', params_in{i}, 'Name', mf_names{i}); end
    
    % 输出先归一化到 [-1, 1]，真实增量在 Simulink 中再缩放和滤波。
    params_out = {[-1.5 -1 -0.5], [-1 -0.5 0], [-0.5 0 0.5], [0 0.5 1], [0.5 1 1.5]};
    fis = addOutput(fis, [-1 1], 'Name', 'dKp');
    for i=1:5, fis = addMF(fis, 'dKp', 'trimf', params_out{i}, 'Name', mf_names{i}); end

    fis = addOutput(fis, [-1 1], 'Name', 'dKi');
    for i=1:5, fis = addMF(fis, 'dKi', 'trimf', params_out{i}, 'Name', mf_names{i}); end

    fis = addOutput(fis, [-1 1], 'Name', 'dKd');
    for i=1:5, fis = addMF(fis, 'dKd', 'trimf', params_out{i}, 'Name', mf_names{i}); end

    kpRules = [
        2 2 2 2 2;
        3 3 3 3 3;
        3 3 3 4 4;
        5 5 5 5 5;
        5 5 5 5 5
    ];
    kiRules = [
        1 1 1 1 1;
        2 2 2 2 2;
        4 4 4 4 4;
        5 5 5 5 5;
        5 5 5 5 5
    ];
    kdRules = [
        5 5 4 3 3;
        5 4 4 3 2;
        4 3 3 3 4;
        2 3 4 4 5;
        3 3 4 5 5
    ];
    ruleList = zeros(25, 7);
    k = 1;
    for eIdx = 1:5
        for ecIdx = 1:5
            ruleList(k, :) = [eIdx ecIdx kpRules(eIdx, ecIdx) kiRules(eIdx, ecIdx) kdRules(eIdx, ecIdx) 1 1];
            k = k + 1;
        end
    end
    fis = addRule(fis, ruleList);
    assignin('base', 'fis_pid', fis);
    disp('>> 模糊自适应 PID 规则库 (fis_pid) 构建完成！');
end

%% ========================================================================
%  模块 2：全自动搭建 Simulink 模糊 PID 控制系统
% =========================================================================
function buildSimulinkModel(modelName)
    disp('>> 正在一键生成 Simulink 模型图纸...');
    oldState = warning('query', 'all');
    warning('off', 'all');
    restoreNewSystemWarnings = onCleanup(@() warning(oldState));
    new_system(modelName);
    delete(restoreNewSystemWarnings);
    open_system(modelName);
    set_param(modelName, 'StopTime', '2');
    
    % --- 极其核心的防卡死解算器配置 ---
    % 强制使用固定步长解算器 (ode3)，步长设为 2ms (0.002s)
    % 完美模拟真实的 MCU 运行机制，彻底解决微分突变导致的变步长卡死问题！
    set_param(modelName, 'SolverType', 'Fixed-step', 'Solver', 'ode3', 'FixedStep', '0.002');
    
    % 放置基础信号模块
    add_block('simulink/Sources/Step', [modelName, '/Target'], 'Position', [45, 300, 80, 335], 'Time', '0', 'Before', '0', 'After', '1000');
    add_block('simulink/Sources/Step', [modelName, '/Load_Disturb'], 'Position', [1480, 405, 1515, 440], 'Time', '1.5', 'Before', '0', 'After', '0');
    add_block('simulink/Math Operations/Add', [modelName, '/Sum_E'], 'Position', [140, 300, 170, 335], 'Inputs', '+-');
    add_block('simulink/Signal Routing/Goto', [modelName, '/Goto_E'], 'Position', [210, 315, 270, 335], 'GotoTag', 'ERR_E');
    add_block('simulink/Signal Routing/Goto', [modelName, '/Goto_EC'], 'Position', [315, 440, 375, 460], 'GotoTag', 'ERR_EC');
    add_block('simulink/Signal Routing/From', [modelName, '/From_E_P'], 'Position', [1130, 150, 1190, 170], 'GotoTag', 'ERR_E');
    add_block('simulink/Signal Routing/From', [modelName, '/From_E_I'], 'Position', [815, 390, 875, 410], 'GotoTag', 'ERR_E');
    add_block('simulink/Signal Routing/From', [modelName, '/From_EC_D'], 'Position', [1130, 455, 1190, 475], 'GotoTag', 'ERR_EC');
    
    add_block('simulink/Math Operations/Gain', [modelName, '/Ke'], 'Position', [230, 215, 285, 250], 'Gain', '0.006');
    add_block('simulink/Continuous/Transfer Fcn', [modelName, '/Deriv_EC'], 'Position', [220, 390, 295, 425], 'Numerator', '[1 0]', 'Denominator', '[0.05 1]');
    add_block('simulink/Math Operations/Gain', [modelName, '/Kec'], 'Position', [330, 390, 385, 425], 'Gain', '0.01');
    add_block('simulink/Discontinuities/Saturation', [modelName, '/Sat_E'], 'Position', [325, 215, 365, 250], 'UpperLimit', '3', 'LowerLimit', '-3');
    add_block('simulink/Discontinuities/Saturation', [modelName, '/Sat_EC'], 'Position', [420, 390, 460, 425], 'UpperLimit', '3', 'LowerLimit', '-3');
    add_block('simulink/Signal Routing/Mux', [modelName, '/Mux_In'], 'Position', [505, 285, 515, 365], 'Inputs', '2', 'DisplayOption', 'bar');
    
    try add_block('fuzblock/Fuzzy Logic Controller', [modelName, '/Fuzzy_Controller'], 'Position', [555, 290, 665, 360]);
    catch, add_block('fuzblock/Fuzzy Logic  Controller', [modelName, '/Fuzzy_Controller'], 'Position', [555, 290, 665, 360]); end
    try set_param([modelName, '/Fuzzy_Controller'], 'FIS', 'fis_pid');
    catch, set_param([modelName, '/Fuzzy_Controller'], 'fismatrix', 'fis_pid'); end
    
    add_block('simulink/Signal Routing/Demux', [modelName, '/Demux_Out'], 'Position', [705, 275, 715, 375], 'Outputs', '3', 'DisplayOption', 'bar');
    add_block('simulink/Math Operations/Gain', [modelName, '/Scale_dKp'], 'Position', [760, 110, 815, 145], 'Gain', '0.35');
    add_block('simulink/Math Operations/Gain', [modelName, '/Scale_dKi'], 'Position', [760, 300, 815, 335], 'Gain', '0.18');
    add_block('simulink/Math Operations/Gain', [modelName, '/Scale_dKd'], 'Position', [760, 490, 815, 525], 'Gain', '0.01');
    add_block('simulink/Continuous/Transfer Fcn', [modelName, '/Filter_dKp'], 'Position', [850, 105, 925, 150], 'Numerator', '[1]', 'Denominator', '[0.08 1]');
    add_block('simulink/Continuous/Transfer Fcn', [modelName, '/Filter_dKi'], 'Position', [850, 295, 925, 340], 'Numerator', '[1]', 'Denominator', '[0.12 1]');
    add_block('simulink/Continuous/Transfer Fcn', [modelName, '/Filter_dKd'], 'Position', [850, 485, 925, 530], 'Numerator', '[1]', 'Denominator', '[0.08 1]');
    add_block('simulink/Math Operations/Gain', [modelName, '/Switch_dKp'], 'Position', [960, 110, 1010, 145], 'Gain', '1');
    add_block('simulink/Math Operations/Gain', [modelName, '/Switch_dKi'], 'Position', [960, 300, 1010, 335], 'Gain', '1');
    add_block('simulink/Math Operations/Gain', [modelName, '/Switch_dKd'], 'Position', [960, 490, 1010, 525], 'Gain', '1');
    
    add_block('simulink/Sources/Constant', [modelName, '/Kp0'], 'Position', [890, 40, 930, 75], 'Value', '2.2');
    add_block('simulink/Sources/Constant', [modelName, '/Ki0'], 'Position', [890, 230, 930, 265], 'Value', '0.04');
    add_block('simulink/Sources/Constant', [modelName, '/Kd0'], 'Position', [890, 570, 930, 605], 'Value', '0.16');
    
    add_block('simulink/Math Operations/Add', [modelName, '/Sum_Kp'], 'Position', [1050, 70, 1080, 105], 'Inputs', '++');
    add_block('simulink/Math Operations/Add', [modelName, '/Sum_Ki'], 'Position', [1050, 260, 1080, 295], 'Inputs', '++');
    add_block('simulink/Math Operations/Add', [modelName, '/Sum_Kd'], 'Position', [1050, 535, 1080, 570], 'Inputs', '++');
    add_block('simulink/Discontinuities/Saturation', [modelName, '/Sat_Kp'], 'Position', [1120, 70, 1160, 105], 'UpperLimit', '3.7', 'LowerLimit', '2.2');
    add_block('simulink/Discontinuities/Saturation', [modelName, '/Sat_Ki'], 'Position', [1120, 260, 1160, 295], 'UpperLimit', '0.28', 'LowerLimit', '0.04');
    add_block('simulink/Discontinuities/Saturation', [modelName, '/Sat_Kd'], 'Position', [1120, 535, 1160, 570], 'UpperLimit', '0.2', 'LowerLimit', '0.16');
    
    add_block('simulink/Math Operations/Product', [modelName, '/Prod_P'], 'Position', [1210, 115, 1250, 155], 'Inputs', '2');
    add_block('simulink/Continuous/Integrator', [modelName, '/Int_E'], 'Position', [890, 385, 945, 420]);
    add_block('simulink/Math Operations/Product', [modelName, '/Prod_I'], 'Position', [1210, 295, 1250, 335], 'Inputs', '2');
    add_block('simulink/Math Operations/Product', [modelName, '/Prod_D'], 'Position', [1210, 480, 1250, 520], 'Inputs', '2');
    
    add_block('simulink/Math Operations/Add', [modelName, '/Sum_PID'], 'Position', [1320, 265, 1355, 365], 'Inputs', '+++');
    
    add_block('simulink/Discontinuities/Saturation', [modelName, '/Voltage_Limit'], 'Position', [1430, 300, 1470, 335], 'UpperLimit', '24', 'LowerLimit', '0');
    
    % --- 核心增益修复点 ---
    % 将电机的放大系数 Numerator 从 [1.5] 改为 [100]，完美匹配饱和限幅
    add_block('simulink/Continuous/Transfer Fcn', [modelName, '/DC_Motor'], 'Position', [1515, 295, 1605, 340], 'Numerator', '[100]', 'Denominator', '[0.0016 0.1 1]');
    add_block('simulink/Math Operations/Add', [modelName, '/Sum_Load'], 'Position', [1660, 300, 1695, 335], 'Inputs', '+-');
    
    add_block('simulink/Sinks/To Workspace', [modelName, '/Out_Speed'], 'Position', [1755, 300, 1815, 335], 'VariableName', 'gui_speed', 'SaveFormat', 'Array');
    add_block('simulink/Sinks/To Workspace', [modelName, '/Out_Params'], 'Position', [1265, 25, 1330, 60], 'VariableName', 'gui_params', 'SaveFormat', 'Array');
    add_block('simulink/Signal Routing/Mux', [modelName, '/Mux_Params'], 'Position', [1205, 15, 1215, 85], 'Inputs', '3', 'DisplayOption', 'bar');

    lines = {
        'Target/1', 'Sum_E/1';      'Sum_E/1', 'Goto_E/1';    'Sum_E/1', 'Ke/1';        'Sum_E/1', 'Deriv_EC/1';
        'Ke/1', 'Sat_E/1';          'Sat_E/1', 'Mux_In/1';
        'Deriv_EC/1', 'Goto_EC/1';  'Deriv_EC/1', 'Kec/1';    'Kec/1', 'Sat_EC/1';      'Sat_EC/1', 'Mux_In/2';
        'Mux_In/1', 'Fuzzy_Controller/1'; 'Fuzzy_Controller/1', 'Demux_Out/1';
        'Demux_Out/1', 'Scale_dKp/1'; 'Scale_dKp/1', 'Filter_dKp/1'; 'Filter_dKp/1', 'Switch_dKp/1';
        'Demux_Out/2', 'Scale_dKi/1'; 'Scale_dKi/1', 'Filter_dKi/1'; 'Filter_dKi/1', 'Switch_dKi/1';
        'Demux_Out/3', 'Scale_dKd/1'; 'Scale_dKd/1', 'Filter_dKd/1'; 'Filter_dKd/1', 'Switch_dKd/1';
        'Kp0/1', 'Sum_Kp/1';  'Switch_dKp/1', 'Sum_Kp/2';
        'Ki0/1', 'Sum_Ki/1';  'Switch_dKi/1', 'Sum_Ki/2';
        'Kd0/1', 'Sum_Kd/1';  'Switch_dKd/1', 'Sum_Kd/2';
        'Sum_Kp/1', 'Sat_Kp/1';  'Sat_Kp/1', 'Prod_P/1';  'From_E_P/1', 'Prod_P/2';
        'From_E_I/1', 'Int_E/1'; 'Sum_Ki/1', 'Sat_Ki/1';  'Sat_Ki/1', 'Prod_I/1';  'Int_E/1', 'Prod_I/2';
        'Sum_Kd/1', 'Sat_Kd/1';  'Sat_Kd/1', 'Prod_D/2';  'From_EC_D/1', 'Prod_D/1';
        'Prod_P/1', 'Sum_PID/1'; 'Prod_I/1', 'Sum_PID/2'; 'Prod_D/1', 'Sum_PID/3';
        'Sum_PID/1', 'Voltage_Limit/1'; 'Voltage_Limit/1', 'DC_Motor/1';
        'DC_Motor/1', 'Sum_Load/1'; 'Load_Disturb/1', 'Sum_Load/2';
        'Sum_Load/1', 'Out_Speed/1';
        'Sat_Kp/1', 'Mux_Params/1'; 'Sat_Ki/1', 'Mux_Params/2'; 'Sat_Kd/1', 'Mux_Params/3';
        'Mux_Params/1', 'Out_Params/1';
    };
    for i=1:size(lines,1)
        try add_line(modelName, lines{i,1}, lines{i,2}, 'autorouting', 'on'); catch; end
    end
    add_line(modelName, 'Sum_Load/1', 'Sum_E/2', 'autorouting', 'on');

    localStyleModel(modelName);
    
    set_param(modelName, 'ZoomFactor', 'FitSystem');
    save_system(modelName);
    disp('>> Simulink 模糊 PID 架构生成完毕！');
end

function localStyleModel(modelName)
    set_param(modelName, 'Location', [40, 80, 1750, 820]);

    localAddAnnotation(modelName, '1 目标转速与误差归一化', [40, 165, 475, 195]);
    localAddAnnotation(modelName, '2 模糊推理：根据 E 与 EC 输出 dKp / dKi / dKd', [545, 165, 1010, 195]);
    localAddAnnotation(modelName, '3 PID 参数限幅与三项合成', [1040, 165, 1365, 195]);
    localAddAnnotation(modelName, '4 电机对象与负载扰动', [1425, 165, 1815, 195]);

    localSetBlockColor(modelName, {'Target', 'Load_Disturb'}, 'lightBlue');
    localSetBlockColor(modelName, {'Goto_E', 'Goto_EC', 'From_E_P', 'From_E_I', 'From_EC_D'}, 'white');
    localHideBlockNames(modelName, {'Goto_E', 'Goto_EC', 'From_E_P', 'From_E_I', 'From_EC_D'});
    localSetBlockColor(modelName, {'Sum_E', 'Sum_PID', 'Sum_Load', 'Sum_Kp', 'Sum_Ki', 'Sum_Kd'}, 'yellow');
    localSetBlockColor(modelName, {'Fuzzy_Controller'}, 'cyan');
    localSetBlockColor(modelName, {'Scale_dKp', 'Scale_dKi', 'Scale_dKd', ...
        'Switch_dKp', 'Switch_dKi', 'Switch_dKd', 'Kp0', 'Ki0', 'Kd0'}, 'orange');
    localSetBlockColor(modelName, {'Sat_E', 'Sat_EC', 'Sat_Kp', 'Sat_Ki', ...
        'Sat_Kd', 'Voltage_Limit'}, 'lightBlue');
    localSetBlockColor(modelName, {'Prod_P', 'Prod_I', 'Prod_D', 'Int_E'}, 'green');
    localSetBlockColor(modelName, {'DC_Motor'}, 'lightBlue');
    localSetBlockColor(modelName, {'Out_Speed', 'Out_Params'}, 'gray');
end

function localHideBlockNames(modelName, blockNames)
    for idx = 1:numel(blockNames)
        try
            set_param([modelName, '/', blockNames{idx}], 'ShowName', 'off');
        catch
        end
    end
end

function localAddAnnotation(modelName, text, position)
    try
        annotation = Simulink.Annotation(modelName, text);
        annotation.Position = position;
        annotation.FontSize = 12;
        annotation.FontWeight = 'bold';
    catch
    end
end

function localSetBlockColor(modelName, blockNames, colorName)
    for idx = 1:numel(blockNames)
        try
            set_param([modelName, '/', blockNames{idx}], 'BackgroundColor', colorName);
        catch
        end
    end
end

%% ========================================================================
%  模块 3：生成交互式 UI 界面
% =========================================================================
function launchGUI(modelName)
    fig = uifigure('Name', '模糊 PID 电机调速', 'Position', [200, 150, 900, 650]);
    fig.Color = [0.94 0.95 0.98];
    
    uilabel(fig, 'Position', [40, 590, 350, 40], 'Text', '模糊 PID 电机调速', 'FontSize', 18, 'FontWeight', 'bold');
    lbl_data = uilabel(fig, 'Position', [480, 590, 400, 40], 'Text', '当前转速: 0 r/min | 实时Kp: 2.2 | Ki: 0.04 | Kd: 0.16', ...
        'FontSize', 14, 'FontWeight', 'bold', 'FontColor', [0.1 0.4 0.7]);
    
    ax = uiaxes(fig, 'Position', [40, 180, 800, 380]);
    grid(ax, 'on'); ax.XColor = 'none'; 
    title(ax, ''); xlabel(ax, ''); ylabel(ax, '转速 (r/min)');
    xlim(ax, [0 2]); ylim(ax, [0 2000]);
    
    pnl = uipanel(fig, 'Position', [30, 20, 840, 140], 'BackgroundColor', 'w');
    
    uilabel(pnl, 'Position', [20, 90, 100, 22], 'Text', '目标转速 (r/min)');
    sld_target = uislider(pnl, 'Position', [120, 100, 150, 3], 'Limits', [500, 2000], 'Value', 1000);
    
    uilabel(pnl, 'Position', [20, 40, 100, 22], 'Text', '基础 Ki');
    sld_ki = uislider(pnl, 'Position', [120, 50, 150, 3], 'Limits', [0.01, 0.2], 'Value', 0.04);
    
    uilabel(pnl, 'Position', [340, 90, 100, 22], 'Text', '基础 Kp');
    sld_kp = uislider(pnl, 'Position', [410, 100, 150, 3], 'Limits', [1, 10], 'Value', 2.2);
    
    uilabel(pnl, 'Position', [340, 40, 100, 22], 'Text', '基础 Kd');
    sld_kd = uislider(pnl, 'Position', [410, 50, 150, 3], 'Limits', [0.1, 1.0], 'Value', 0.16);
    
    bg = uibuttongroup(pnl, 'Position', [600, 80, 200, 40]);
    uitogglebutton(bg, 'Position', [0, 0, 100, 40], 'Text', '传统 PID', 'FontSize', 12);
    btn_fpid = uitogglebutton(bg, 'Position', [100, 0, 100, 40], 'Text', '模糊 PID', 'FontSize', 12, 'Value', 1);
    
    btn_disturb = uibutton(pnl, 'Position', [600, 20, 200, 40], 'Text', '施加负载扰动', 'BackgroundColor', [0.9 0.9 0.9]);
    
    % UI 回调绑定
    updateSim = @(src, event) runVisualSim(modelName, ax, lbl_data, sld_target, sld_kp, sld_ki, sld_kd, btn_fpid, 0);
    applyDisturb = @(src, event) runVisualSim(modelName, ax, lbl_data, sld_target, sld_kp, sld_ki, sld_kd, btn_fpid, 300);
    
    sld_target.ValueChangedFcn = updateSim;
    sld_kp.ValueChangedFcn = updateSim;
    sld_ki.ValueChangedFcn = updateSim;
    sld_kd.ValueChangedFcn = updateSim;
    bg.SelectionChangedFcn = updateSim;
    btn_disturb.ButtonPushedFcn = applyDisturb;
    
    updateSim([], []);
end

%% ========================================================================
%  回调函数：刷新数据与绘图 (已加入防抖锁和异常捕获)
% =========================================================================
function runVisualSim(modelName, ax, lbl_data, sld_target, sld_kp, sld_ki, sld_kd, btn_fpid, dist_val)
    % --- 防并发锁 (排队机制) ---
    persistent isSimulating;
    if isempty(isSimulating)
        isSimulating = false;
    end
    if isSimulating
        return; 
    end
    isSimulating = true; % 锁定大门

    try
        modelName = localEnsureModelReady(modelName);

        % 1. 向 Simulink 写入参数
        set_param([modelName, '/Target'], 'After', num2str(sld_target.Value));
        set_param([modelName, '/Kp0'], 'Value', num2str(sld_kp.Value));
        set_param([modelName, '/Ki0'], 'Value', num2str(sld_ki.Value));
        set_param([modelName, '/Kd0'], 'Value', num2str(sld_kd.Value));
        set_param([modelName, '/Sat_Kp'], 'LowerLimit', num2str(sld_kp.Value), ...
            'UpperLimit', num2str(sld_kp.Value + 1.5));
        set_param([modelName, '/Sat_Ki'], 'LowerLimit', num2str(sld_ki.Value), ...
            'UpperLimit', num2str(sld_ki.Value + 0.24));
        set_param([modelName, '/Sat_Kd'], 'LowerLimit', num2str(sld_kd.Value), ...
            'UpperLimit', num2str(sld_kd.Value + 0.04));
        
        isFuzzy = btn_fpid.Value;
        fuzzyGain = num2str(double(isFuzzy));
        set_param([modelName, '/Switch_dKp'], 'Gain', fuzzyGain);
        set_param([modelName, '/Switch_dKi'], 'Gain', fuzzyGain);
        set_param([modelName, '/Switch_dKd'], 'Gain', fuzzyGain);
        set_param([modelName, '/Load_Disturb'], 'After', num2str(dist_val));
        
        % --- 隔离打印警告 ---
        oldState = warning('query', 'all'); 
        restoreWarnings = onCleanup(@() warning(oldState));
        warning('off', 'all'); 
        
        % 2. 运行仿真获取数据
        simOut = sim(modelName, 'ReturnWorkspaceOutputs', 'on');
        
        % 3. 数据提取与安全处理
        time = simOut.tout;
        speed = localGetSimValue(simOut, 'gui_speed');
        params = localGetSimValue(simOut, 'gui_params');
        speed = localNumericSignal(speed);
        params = localNumericSignal(params);
        speed = speed(:);
        
        % 4. 动态绘图
        plot(ax, time, speed, '-', 'Color', [0.1 0.4 0.9], 'LineWidth', 3);
        hold(ax, 'on');
        yline(ax, sld_target.Value, '--', 'Color', [0.6 0.6 0.6], 'LineWidth', 2);
        hold(ax, 'off');
        
        if isFuzzy
            title(ax, '【模糊 PID】参数实时动态自适应调整中...', 'Color', [0.1 0.6 0.2]);
        else
            title(ax, '【传统 PID】参数固定，无自适应能力', 'Color', [0.5 0.5 0.5]);
        end
        
        % 刷新仪表盘
        final_spd = speed(end);
        curr_kp = params(end, 1);
        curr_ki = params(end, 2);
        curr_kd = params(end, 3);
        
        lbl_data.Text = sprintf('当前转速: %d r/min  |  实时Kp: %.2f  |  Ki: %.3f  |  Kd: %.2f', ...
            round(final_spd), curr_kp, curr_ki, curr_kd);
            
    catch ME
        % --- 异常退出安全网 ---
        warning('on', 'all');
        isSimulating = false; 
        disp(['仿真运行被中断: ', ME.message]);
    end

    % 任务完美结束，开锁放行下一个指令
    isSimulating = false; 
end

function modelName = localEnsureModelReady(modelName)
    if ~bdIsLoaded(modelName)
        if exist([modelName, '.slx'], 'file') == 2
            load_system(modelName);
        else
            createFuzzyPID_FIS();
            buildSimulinkModel(modelName);
        end
    end

    targetPath = [modelName, '/Target'];
    try
        get_param(targetPath, 'Handle');
    catch
        if bdIsLoaded(modelName)
            close_system(modelName, 0);
        end
        createFuzzyPID_FIS();
        buildSimulinkModel(modelName);
    end

    open_system(modelName);
end

function value = localGetSimValue(simOut, varName)
    try
        value = simOut.get(varName);
    catch
        value = evalin('base', varName);
    end
end

function value = localNumericSignal(value)
    if isa(value, 'timeseries')
        value = value.Data;
    elseif isstruct(value) && isfield(value, 'signals')
        value = value.signals.values;
    end
end
