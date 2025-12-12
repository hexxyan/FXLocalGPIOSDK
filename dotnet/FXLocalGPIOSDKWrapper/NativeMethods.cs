using System;
using System.Runtime.InteropServices;

namespace FXLocalGPIO.SDK
{
    /// <summary>
    /// 原生方法委托定义（用于动态加载）
    /// </summary>
    internal static class NativeMethods
    {
        /// <summary>输入变化回调委托</summary>
        [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
        public delegate void InputCallbackDelegate(int index, int value, ulong timestamp);

        /// <summary>初始化函数委托</summary>
        [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
        public delegate int InitDelegate(string? driverName);

        /// <summary>反初始化函数委托</summary>
        [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
        public delegate int DeinitDelegate();

        /// <summary>单点写输出委托</summary>
        [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
        public delegate int SetOutputDelegate(int index, int value);

        /// <summary>批量写输出委托</summary>
        [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
        public delegate int SetBatchOutputDelegate(uint mask, uint value);

        /// <summary>单点读输入委托</summary>
        [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
        public delegate int GetInputDelegate(int index);

        /// <summary>批量读输入委托</summary>
        [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
        public delegate int ReadBatchInputDelegate();

        /// <summary>获取全部状态委托</summary>
        [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
        public delegate int GetAllDelegate(out uint inputs, out uint outputs);

        /// <summary>注册回调委托</summary>
        [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
        public delegate int RegisterCallbackDelegate(InputCallbackDelegate callback);

        [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
        public delegate int ConfigureFilterDelegate(int pinIndex, int type, uint windowSizeMs, 
                                                    uint risingThreshold, uint fallingThreshold,
                                                    uint countThreshold, uint timeWindowMs,
                                                    uint timeThreshold, int edgeType);

        [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
        public delegate int RemoveFilterDelegate(int pinIndex);

        /// <summary>启动监控委托</summary>
        [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
        public delegate int StartMonitoringDelegate(int intervalMs);

        /// <summary>停止监控委托</summary>
        [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
        public delegate int StopMonitoringDelegate();
    }
}
