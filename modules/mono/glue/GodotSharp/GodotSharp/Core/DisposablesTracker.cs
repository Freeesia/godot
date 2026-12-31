using System;
using System.Collections.Concurrent;
using System.Runtime.InteropServices;
using System.Threading;
using Godot.NativeInterop;

#nullable enable

namespace Godot
{
    internal static class DisposablesTracker
    {
        [UnmanagedCallersOnly]
        internal static void OnGodotShuttingDown()
        {
            try
            {
                OnGodotShuttingDownImpl();
            }
            catch (Exception e)
            {
                ExceptionUtils.LogException(e);
            }
        }

        private static void OnGodotShuttingDownImpl()
        {
            bool isStdoutVerbose;

            try
            {
                isStdoutVerbose = OS.IsStdOutVerbose();
            }
            catch (ObjectDisposedException)
            {
                // OS singleton already disposed. Maybe OnUnloading was called twice.
                isStdoutVerbose = false;
            }

            if (isStdoutVerbose)
                GD.Print("Unloading: Disposing tracked instances...");

            // Dispose Godot Objects first, and only then dispose other disposables
            // like StringName, NodePath, Godot.Collections.Array/Dictionary, etc.
            // The Godot Object Dispose() method may need any of the later instances.

            foreach (WeakReference<GodotObject> item in GodotObjectInstances.Keys)
            {
                if (item.TryGetTarget(out GodotObject? self))
                    self.Dispose();
            }

            foreach (WeakReference<IDisposable> item in OtherInstances)
            {
                if (item.TryGetTarget(out IDisposable? self))
                    self.Dispose();
            }

            if (isStdoutVerbose)
                GD.Print("Unloading: Finished disposing tracked instances.");
        }

        private static ConcurrentDictionary<WeakReference<GodotObject>, byte> GodotObjectInstances { get; } =
            new();

        // Every weak reference ever created for an IDisposable. They are reused instead of dropped, because the GC
        // frees the handles of dropped weak references one by one while all threads are paused.
        private static ConcurrentBag<WeakReference<IDisposable>> OtherInstances { get; } = new();

        private static ConcurrentBag<WeakReference<IDisposable>> FreeWeakReferences { get; } = new();

        public static WeakReference<GodotObject> RegisterGodotObject(GodotObject godotObject)
        {
            var weakReferenceToSelf = new WeakReference<GodotObject>(godotObject);
            GodotObjectInstances.TryAdd(weakReferenceToSelf, 0);
            return weakReferenceToSelf;
        }

        public static WeakReference<IDisposable> RegisterDisposable(IDisposable disposable)
        {
            if (FreeWeakReferences.TryTake(out WeakReference<IDisposable>? weakReferenceToSelf))
            {
                weakReferenceToSelf.SetTarget(disposable);
            }
            else
            {
                weakReferenceToSelf = new WeakReference<IDisposable>(disposable);
                OtherInstances.Add(weakReferenceToSelf);
            }

            return weakReferenceToSelf;
        }

        public static void UnregisterGodotObject(GodotObject godotObject, WeakReference<GodotObject> weakReferenceToSelf)
        {
            if (!GodotObjectInstances.TryRemove(weakReferenceToSelf, out _))
                throw new ArgumentException("Godot Object not registered.", nameof(weakReferenceToSelf));
        }

        public static void UnregisterDisposable(ref WeakReference<IDisposable>? weakReferenceToSelf)
        {
            // Return it only once. After that, it may already belong to another instance.
            if (Interlocked.Exchange(ref weakReferenceToSelf, null) is { } weakReference)
            {
                weakReference.SetTarget(null!);
                FreeWeakReferences.Add(weakReference);
            }
        }
    }
}
