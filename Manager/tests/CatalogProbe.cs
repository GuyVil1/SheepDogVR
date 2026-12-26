using System;
using System.IO;
using System.Net;
using System.Reflection;
using System.Collections;
using System.Runtime.Versioning;

class CatalogProbe {
    static int Main(string[] args) {
        try {
            var binary=Path.GetFullPath(args[0]);
            var assembly=Assembly.LoadFile(binary);
            var target=assembly.GetCustomAttribute<TargetFrameworkAttribute>();
            Console.WriteLine("Manager {0} target={1} initial={2}",assembly.GetName().Version,
                target==null?"unspecified":target.FrameworkName,ServicePointManager.SecurityProtocol);
            var dir=Path.Combine(Path.GetFullPath(args[1]),Guid.NewGuid().ToString("N"));
            var type=assembly.GetType("SheepDogVR.Engine",true);
            var engine=Activator.CreateInstance(type,Path.Combine(dir,"state"),Path.Combine(dir,"profile"),dir);
            type.GetMethod("Check").Invoke(engine,null);
            var items=(IDictionary)type.GetField("catalog").GetValue(engine);
            foreach(string key in new[]{"Manager","PCVR","Quest"}) {
                var item=items[key];
                if(item==null)throw new Exception("Missing release entry: "+key);
                Console.WriteLine("{0} {1}",key,item.GetType().GetField("version").GetValue(item));
            }
            Console.WriteLine("Live catalog verified");
            if(ServicePointManager.ServerCertificateValidationCallback!=null)
                throw new Exception("Unexpected certificate callback");
            return 0;
        }catch(Exception e){
            var error=e.GetBaseException();
            Console.WriteLine(error.GetType().Name+" "+error.Message);
            var web=error as WebException;
            if(web!=null)Console.WriteLine(web.Status);
            return 1;
        }finally{
            Console.WriteLine("Final protocols={0}, default certificate validation={1}",
                ServicePointManager.SecurityProtocol, ServicePointManager.ServerCertificateValidationCallback==null);
        }
    }
}
