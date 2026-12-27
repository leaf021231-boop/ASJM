using Avalonia;
using System;
using System.IO;
using System.Threading.Tasks;
using TrRebootTools.Shared;
using TrRebootTools.Shared.Cdc;
using TrRebootTools.Shared.Forms;
using TrRebootTools.Shared.Util;

namespace TrRebootTools.HookTool
{
    internal class Program
    {
        public static AppBuilder BuildAvaloniaApp()
        {
            return App.Build(() => new MainWindow());
        }

        [STAThread]
        public static void Main(string[] args)
        {
            App.Run(() => MainInternalAsync(args));
        }

        private static async Task MainInternalAsync(string[] args)
        {
            try
            {
                await App.ShowDialogAsync(new Panel());
            }
            catch (Exception ex)
            {
                await MessageBox.ShowErrorAsync(ex);
            }
        }
    }
}
