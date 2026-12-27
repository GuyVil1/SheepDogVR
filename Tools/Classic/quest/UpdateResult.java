package org.sheepdogvr.bootstrap;

import android.app.Activity;
import android.content.Intent;
import android.content.pm.PackageInstaller;
import android.os.Bundle;
import android.widget.Toast;
import java.util.Locale;

// Only the explicit PackageInstaller callback may enter this non-exported activity.
public final class UpdateResult extends Activity {
    @Override public void onCreate(Bundle state) {
        super.onCreate(state);
        boolean fr="fr".equals(Locale.getDefault().getLanguage());
        int status=getIntent().getIntExtra(PackageInstaller.EXTRA_STATUS,PackageInstaller.STATUS_FAILURE);
        String msg=fr?"Installation refusée. Conservez le jeu installé.":"Installation failed. Keep the installed game.";
        switch(status){
            case PackageInstaller.STATUS_PENDING_USER_ACTION:
                Intent confirm=getIntent().getParcelableExtra(Intent.EXTRA_INTENT);
                if(confirm!=null)try{
                    startActivity(confirm);
                    finish();
                    return;
                }catch(RuntimeException ignored){}
                break;
            case PackageInstaller.STATUS_SUCCESS:
                msg=fr?"Mise à jour installée. Rouvrez SheepDogVR.":"Update installed. Open SheepDogVR again.";
                break;
            case PackageInstaller.STATUS_FAILURE_ABORTED:
                msg=fr?"Installation annulée.":"Installation cancelled.";
                break;
            case PackageInstaller.STATUS_FAILURE_STORAGE:
                msg=fr?"Espace insuffisant.":"Not enough storage.";
                break;
            case PackageInstaller.STATUS_FAILURE_BLOCKED:
                msg=fr?"Installation bloquée par Android.":"Android blocked installation.";
                break;
            case PackageInstaller.STATUS_FAILURE_CONFLICT:
                msg=fr?"Application incompatible. Ne désinstallez rien.":"Package conflict. Do not uninstall.";
                break;
        }
        Toast.makeText(this,msg,Toast.LENGTH_LONG).show();
        finish();
    }
}
