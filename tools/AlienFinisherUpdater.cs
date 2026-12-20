using System;
using System.Diagnostics;
using System.Drawing;
using System.IO;
using System.Windows.Forms;

namespace AlienFinisherUpdater
{
    static class Program
    {
        [STAThread]
        static void Main()
        {
            Application.EnableVisualStyles();
            Application.SetCompatibleTextRenderingDefault(false);
            Application.Run(new UpdaterForm());
        }
    }

    public class UpdaterForm : Form
    {
        private TextBox txtCurrentDir;
        private TextBox txtNewDir;
        private CheckBox chkBackup;
        private CheckBox chkInstallVst3;
        private Button btnUpdate;
        private Label lblStatus;

        public UpdaterForm()
        {
            Text = "Alien Finisher - Mise a jour";
            ClientSize = new Size(560, 275);
            FormBorderStyle = FormBorderStyle.FixedDialog;
            MaximizeBox = false;
            StartPosition = FormStartPosition.CenterScreen;
            BackColor = Color.FromArgb(14, 17, 22);
            ForeColor = Color.FromArgb(226, 234, 244);
            Font = new Font("Segoe UI", 9.0f);

            string appDir = AppDomain.CurrentDomain.BaseDirectory.TrimEnd(Path.DirectorySeparatorChar, Path.AltDirectorySeparatorChar);

            Label lblTitle = new Label();
            lblTitle.Text = "Mettre a jour Alien Finisher";
            lblTitle.Font = new Font("Segoe UI", 12.0f, FontStyle.Bold);
            lblTitle.ForeColor = Color.FromArgb(126, 232, 255);
            lblTitle.SetBounds(18, 14, 524, 26);
            Controls.Add(lblTitle);

            Label lblDesc = new Label();
            lblDesc.Text = "Remplace Standalone, VST3 et les scripts par la nouvelle version decompressee.\r\nTes feedbacks et modeles ONNX existants (si absents de la MAJ) sont conserves.";
            lblDesc.ForeColor = Color.FromArgb(154, 168, 186);
            lblDesc.SetBounds(18, 42, 524, 34);
            Controls.Add(lblDesc);

            Label lblCur = new Label();
            lblCur.Text = "Dossier actuel (installe) :";
            lblCur.SetBounds(18, 86, 240, 18);
            Controls.Add(lblCur);

            txtCurrentDir = new TextBox();
            txtCurrentDir.Text = appDir;
            txtCurrentDir.BackColor = Color.FromArgb(22, 27, 35);
            txtCurrentDir.ForeColor = Color.White;
            txtCurrentDir.BorderStyle = BorderStyle.FixedSingle;
            txtCurrentDir.SetBounds(18, 106, 428, 24);
            Controls.Add(txtCurrentDir);

            Button btnBrowseCur = CreateFlatButton("Parcourir...", 454, 105, 88, 25);
            btnBrowseCur.Click += delegate { BrowseFolder(txtCurrentDir, "Choisis le dossier actuel d'Alien Finisher"); };
            Controls.Add(btnBrowseCur);

            Label lblNew = new Label();
            lblNew.Text = "Nouvelle version decompressee :";
            lblNew.SetBounds(18, 138, 260, 18);
            Controls.Add(lblNew);

            txtNewDir = new TextBox();
            txtNewDir.BackColor = Color.FromArgb(22, 27, 35);
            txtNewDir.ForeColor = Color.White;
            txtNewDir.BorderStyle = BorderStyle.FixedSingle;
            txtNewDir.SetBounds(18, 158, 428, 24);
            Controls.Add(txtNewDir);

            Button btnBrowseNew = CreateFlatButton("Parcourir...", 454, 157, 88, 25);
            btnBrowseNew.Click += delegate { BrowseFolder(txtNewDir, "Choisis le dossier de la nouvelle version decompressee"); };
            Controls.Add(btnBrowseNew);

            chkBackup = new CheckBox();
            chkBackup.Text = "Sauvegarder l'ancienne version avant remplacement";
            chkBackup.Checked = true;
            chkBackup.SetBounds(18, 192, 330, 20);
            Controls.Add(chkBackup);

            chkInstallVst3 = new CheckBox();
            chkInstallVst3.Text = "Lancer aussi installer_vst3.bat apres la mise a jour (FL Studio / DAW)";
            chkInstallVst3.Checked = true;
            chkInstallVst3.SetBounds(18, 214, 410, 20);
            Controls.Add(chkInstallVst3);

            lblStatus = new Label();
            lblStatus.Text = "Pret.";
            lblStatus.ForeColor = Color.FromArgb(142, 160, 180);
            lblStatus.SetBounds(18, 243, 330, 20);
            Controls.Add(lblStatus);

            btnUpdate = CreateFlatButton("Mettre a jour", 374, 236, 168, 30);
            btnUpdate.BackColor = Color.FromArgb(22, 58, 72);
            btnUpdate.ForeColor = Color.FromArgb(210, 249, 255);
            btnUpdate.Font = new Font("Segoe UI", 9.0f, FontStyle.Bold);
            btnUpdate.Click += OnUpdateClicked;
            Controls.Add(btnUpdate);
        }

        private Button CreateFlatButton(string text, int x, int y, int w, int h)
        {
            Button btn = new Button();
            btn.Text = text;
            btn.FlatStyle = FlatStyle.Flat;
            btn.FlatAppearance.BorderColor = Color.FromArgb(70, 96, 118);
            btn.BackColor = Color.FromArgb(28, 34, 44);
            btn.ForeColor = Color.FromArgb(226, 234, 244);
            btn.SetBounds(x, y, w, h);
            return btn;
        }

        private void BrowseFolder(TextBox target, string description)
        {
            using (FolderBrowserDialog dlg = new FolderBrowserDialog())
            {
                dlg.Description = description;
                if (!string.IsNullOrWhiteSpace(target.Text) && Directory.Exists(target.Text))
                    dlg.SelectedPath = target.Text;
                if (dlg.ShowDialog(this) == DialogResult.OK)
                    target.Text = dlg.SelectedPath;
            }
        }

        private void OnUpdateClicked(object sender, EventArgs e)
        {
            string dst = txtCurrentDir.Text.Trim().TrimEnd(Path.DirectorySeparatorChar, Path.AltDirectorySeparatorChar);
            string src = txtNewDir.Text.Trim().TrimEnd(Path.DirectorySeparatorChar, Path.AltDirectorySeparatorChar);

            if (string.IsNullOrEmpty(dst) || !Directory.Exists(dst))
            {
                MessageBox.Show(this, "Le dossier actuel est introuvable.", "Erreur", MessageBoxButtons.OK, MessageBoxIcon.Warning);
                return;
            }
            if (string.IsNullOrEmpty(src) || !Directory.Exists(src))
            {
                MessageBox.Show(this, "Choisis d'abord le dossier de la nouvelle version decompressee.", "Erreur", MessageBoxButtons.OK, MessageBoxIcon.Warning);
                return;
            }
            if (string.Equals(Path.GetFullPath(dst), Path.GetFullPath(src), StringComparison.OrdinalIgnoreCase))
            {
                MessageBox.Show(this, "Le dossier source et le dossier actuel doivent etre differents.", "Erreur", MessageBoxButtons.OK, MessageBoxIcon.Warning);
                return;
            }
            if (!Directory.Exists(Path.Combine(src, "Standalone")) && !Directory.Exists(Path.Combine(src, "VST3")))
            {
                MessageBox.Show(this, "Le dossier selectionne ne contient ni 'Standalone' ni 'VST3'.\r\nVerifie que tu as bien decompresse le ZIP et choisi le bon dossier.", "Dossier invalide", MessageBoxButtons.OK, MessageBoxIcon.Warning);
                return;
            }

            btnUpdate.Enabled = false;
            lblStatus.Text = "Mise a jour en cours...";
            Application.DoEvents();

            try
            {
                string selfPath = Path.GetFullPath(Application.ExecutablePath);

                // 1. Sauvegarde optionnelle des dossiers remplaces (sans copier les feedbacks)
                if (chkBackup.Checked)
                {
                    string stamp = DateTime.Now.ToString("yyyyMMdd_HHmmss");
                    string backupDir = Path.Combine(dst, "backup_avant_maj_" + stamp);
                    string oldSt = Path.Combine(dst, "Standalone");
                    string oldVst = Path.Combine(dst, "VST3");
                    if (Directory.Exists(oldSt))
                        CopyDirectory(oldSt, Path.Combine(backupDir, "Standalone"));
                    if (Directory.Exists(oldVst))
                        CopyDirectory(oldVst, Path.Combine(backupDir, "VST3"));
                }

                // 2. Sauvegarder les modeles ONNX existants si la nouvelle MAJ n'en contient pas
                bool srcHasModels = DirectoryHasAnyFile(Path.Combine(src, "Models"), "*.onnx");
                string preservedModelsDir = Path.Combine(Path.GetTempPath(), "af_models_keep_" + Guid.NewGuid().ToString("N"));
                bool keptModels = false;
                if (!srcHasModels && DirectoryHasAnyFile(Path.Combine(dst, "Models"), "*.onnx"))
                {
                    CopyDirectory(Path.Combine(dst, "Models"), preservedModelsDir);
                    keptModels = true;
                }

                // 3. Remplacer Standalone et VST3
                string srcSt = Path.Combine(src, "Standalone");
                if (Directory.Exists(srcSt))
                {
                    string dstSt = Path.Combine(dst, "Standalone");
                    ReplaceDirectory(srcSt, dstSt);
                    if (keptModels)
                        CopyDirectory(preservedModelsDir, dstSt);
                }

                string srcVst = Path.Combine(src, "VST3");
                if (Directory.Exists(srcVst))
                {
                    ReplaceDirectory(srcVst, Path.Combine(dst, "VST3"));
                }

                // 4. Mettre a jour Models (uniquement si la nouvelle version en contient)
                if (srcHasModels)
                {
                    ReplaceDirectory(Path.Combine(src, "Models"), Path.Combine(dst, "Models"));
                }
                else if (keptModels)
                {
                    try { Directory.Delete(preservedModelsDir, true); } catch { }
                }

                // 5. Mettre a jour les scripts et LISEZMOI (sans ecraser Feedback\ ni cet exe en cours)
                foreach (string file in Directory.GetFiles(src))
                {
                    string name = Path.GetFileName(file);
                    string ext = Path.GetExtension(name).ToLowerInvariant();
                    if (ext != ".bat" && ext != ".txt" && ext != ".exe")
                        continue;

                    string targetFile = Path.Combine(dst, name);
                    if (string.Equals(Path.GetFullPath(targetFile), selfPath, StringComparison.OrdinalIgnoreCase))
                    {
                        // Ne peut pas ecraser un .exe en cours d'execution
                        File.Copy(file, targetFile + ".new", true);
                    }
                    else
                    {
                        File.Copy(file, targetFile, true);
                    }
                }

                // Creer Feedback si absent (sans jamais toucher a son contenu existant)
                string dstFb = Path.Combine(dst, "Feedback");
                if (!Directory.Exists(dstFb))
                    Directory.CreateDirectory(dstFb);

                // 6. Installation VST3 optionnelle
                if (chkInstallVst3.Checked)
                {
                    string installerBat = Path.Combine(dst, "installer_vst3.bat");
                    if (File.Exists(installerBat))
                    {
                        ProcessStartInfo psi = new ProcessStartInfo();
                        psi.FileName = installerBat;
                        psi.WorkingDirectory = dst;
                        psi.UseShellExecute = true;
                        Process.Start(psi);
                    }
                }

                lblStatus.Text = "Mise a jour terminee !";
                MessageBox.Show(this,
                    "Mise a jour terminee avec succes !\r\n\r\n" +
                    "- Tes feedbacks ont ete conserves.\r\n" +
                    (srcHasModels ? "- Les nouveaux modeles ONNX ont ete installes." : "- Les modeles ONNX precedents (s'ils existaient) ont ete conserves."),
                    "Alien Finisher",
                    MessageBoxButtons.OK,
                    MessageBoxIcon.Information);
            }
            catch (IOException ex)
            {
                lblStatus.Text = "Erreur (fichier verrouille).";
                MessageBox.Show(this,
                    "Impossible de remplacer un fichier car il est probablement ouvert.\r\nFerme Alien Finisher et FL Studio puis reessaie.\r\n\r\nDetail : " + ex.Message,
                    "Fichier verrouille",
                    MessageBoxButtons.OK,
                    MessageBoxIcon.Error);
            }
            catch (Exception ex)
            {
                lblStatus.Text = "Erreur pendant la mise a jour.";
                MessageBox.Show(this,
                    "La mise a jour a echoue :\r\n" + ex.Message,
                    "Erreur",
                    MessageBoxButtons.OK,
                    MessageBoxIcon.Error);
            }
            finally
            {
                btnUpdate.Enabled = true;
            }
        }

        private static bool DirectoryHasAnyFile(string dir, string pattern)
        {
            return Directory.Exists(dir) && Directory.GetFiles(dir, pattern).Length > 0;
        }

        private static void ReplaceDirectory(string src, string dst)
        {
            if (Directory.Exists(dst))
                Directory.Delete(dst, true);
            CopyDirectory(src, dst);
        }

        private static void CopyDirectory(string src, string dst)
        {
            Directory.CreateDirectory(dst);
            foreach (string file in Directory.GetFiles(src))
            {
                string destFile = Path.Combine(dst, Path.GetFileName(file));
                File.Copy(file, destFile, true);
            }
            foreach (string subDir in Directory.GetDirectories(src))
            {
                string destSub = Path.Combine(dst, Path.GetFileName(subDir));
                CopyDirectory(subDir, destSub);
            }
        }
    }
}
